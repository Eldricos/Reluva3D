// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wave_out.h"

#include "audio/mixer.h"
#include "common/bytes.h"
#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <deque>
#include <map>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr uint32_t kBadDevice = 2;
constexpr uint32_t kInvalidHandle = 5;
constexpr uint32_t kNoDriver = 6;
constexpr uint32_t kNotSupported = 8;
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kBadFormat = 32;
constexpr uint32_t kStillPlaying = 33;
constexpr uint32_t kUnprepared = 34;

constexpr uint32_t kHeaderSize = 32;
constexpr uint32_t kHeaderFlags = 16;
constexpr uint32_t kHeaderLoops = 20;
constexpr uint32_t kDone = 1;
constexpr uint32_t kPrepared = 2;
constexpr uint32_t kBeginLoop = 4;
constexpr uint32_t kEndLoop = 8;
constexpr uint32_t kInQueue = 16;
constexpr uint32_t kMapper = 0xffffffff;

// MMTIME's kinds.
constexpr uint32_t kTimeMs = 1;
constexpr uint32_t kTimeSamples = 2;
constexpr uint32_t kTimeBytes = 4;

constexpr uint32_t kOpenMessage = 0x3bb;
constexpr uint32_t kCloseMessage = 0x3bc;
constexpr uint32_t kDoneMessage = 0x3bd;

struct WaveDevice : KernelObject {
    std::shared_ptr<audio::SoundQueue> queue;
    std::deque<uint32_t> pending;
    audio::SoundHandle output = audio::kNoSound;
    uint32_t handle = 0;
    DeviceCallback callback;
    int rate = 0;
    int channels = 0;
    int bits = 0;
};

bool validHeader(Cpu &cpu) {
    return cpu.arg(1) && cpu.arg(2) >= kHeaderSize && cpu.valid(cpu.arg(1), kHeaderSize);
}

void markDone(Cpu &cpu, uint32_t header) {
    if (cpu.valid(header, kHeaderSize))
        cpu.write32(header + kHeaderFlags, (cpu.read32(header + kHeaderFlags) & ~kInQueue) | kDone);
}

} // namespace

struct WaveOut::State {
    Win32Process &process;
    audio::Mixer *mixer;
    std::map<uint32_t, std::shared_ptr<WaveDevice>> devices;
    DeviceMessages messages;
    std::shared_ptr<SoundLines> lines;

    State(Win32Process &process, audio::Mixer *mixer, std::shared_ptr<SoundLines> l)
        : process(process), mixer(mixer), messages(process, "waveOut callbacks"), lines(std::move(l)) {
        lines->onChange([this](SoundLines::Line, bool) {
            for (const auto &[handle, dev] : devices)
                setVolume(*dev);
        });
        messages.due = [this] { return bufferDone(); };
        messages.work = [this](Cpu &cpu) { finishBuffers(cpu); };
    }

    std::shared_ptr<WaveDevice> device(uint32_t handle) const {
        const auto found = devices.find(handle);
        return found != devices.end() ? found->second : nullptr;
    }

    void setVolume(const WaveDevice &dev) const { lines->apply(*mixer, dev.output, SoundLines::kWave); }

    void start(WaveDevice &dev) const {
        dev.queue = std::make_shared<audio::SoundQueue>();
        dev.output = mixer->playOutput(dev.queue, audio::SoundType::kEffects);
        setVolume(dev);
    }

    // Volume and capabilities may be asked of the device's number too.
    bool isDevice(uint32_t handleOrId) const {
        return mixer && (handleOrId == 0 || handleOrId == kMapper || devices.count(handleOrId));
    }

    bool bufferDone() const {
        return std::any_of(devices.begin(), devices.end(), [](const auto &entry) {
            const auto &dev = *entry.second;
            return !dev.pending.empty() && dev.pending.size() > dev.queue->queued();
        });
    }

    void finishBuffers(Cpu &cpu) {
        // The output thread only sees host PCM. Guest headers and callbacks belong to the emulated process.
        for (const auto &[handle, dev] : devices) {
            const size_t queued = dev->queue->queued();
            while (dev->pending.size() > queued) {
                const uint32_t header = dev->pending.front();
                dev->pending.pop_front();
                markDone(cpu, header);
                messages.post(cpu, dev->callback, handle, kDoneMessage, header);
            }
        }
    }
};

WaveOut::WaveOut(Win32Process &process, audio::Mixer *mixer, std::shared_ptr<SoundLines> lines)
    : _state(std::make_unique<State>(process, mixer, orOwnLines(std::move(lines)))) {
    const auto add = [&process](const char *name, int arguments, Cpu::Native function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    add("waveOutGetNumDevs", 0, [mixer](Cpu &) { return mixer ? 1u : 0u; });
    add("waveOutOpen", 6, [this](Cpu &cpu) {
        constexpr uint32_t kFormatQuery = 1;
        if (!_state->mixer)
            return kNoDriver;
        if (cpu.arg(1) && cpu.arg(1) != kMapper)
            return kBadDevice;
        const uint32_t format = cpu.arg(2);
        if (!format || !cpu.valid(format, 16))
            return kInvalidParameter;
        const int channels = cpu.read16(format + 2);
        const uint32_t rate = cpu.read32(format + 4);
        const int bits = cpu.read16(format + 14);
        if (cpu.read16(format) != 1 || channels < 1 || channels > 2 || (bits != 8 && bits != 16) || !rate ||
            rate > 192000 || cpu.read16(format + 12) != channels * (bits / 8))
            return kBadFormat;
        const uint32_t flags = cpu.arg(5);
        if (flags & kFormatQuery)
            return 0u;
        if (!_state->process.hostThreads() || !_state->process.currentThread())
            return kNoDriver;
        const uint32_t out = cpu.arg(0);
        auto dev = std::make_shared<WaveDevice>();
        if (!out || !cpu.valid(out, 4) || !dev->callback.set(flags, cpu.arg(3), cpu.arg(4)))
            return kInvalidParameter;
        dev->rate = int(rate);
        dev->channels = channels;
        dev->bits = bits;
        _state->start(*dev);
        dev->handle = _state->process.addHandle(dev);
        _state->devices.emplace(dev->handle, dev);
        cpu.write32(out, dev->handle);
        _state->messages.post(cpu, dev->callback, dev->handle, kOpenMessage);
        _state->messages.start(cpu);
        return 0u;
    });
    add("waveOutGetDevCapsA", 3, [this](Cpu &cpu) {
        if (!_state->mixer)
            return kNoDriver;
        if (!_state->isDevice(cpu.arg(0)))
            return kBadDevice;
        const uint32_t out = cpu.arg(1);
        if (!out || cpu.arg(2) < 52 || !cpu.valid(out, 52))
            return kInvalidParameter;
        std::fill_n(cpu.memory().data() + out, 52, uint8_t(0));
        cpu.write32(out + 4, 0x0100);
        cpu.writeString(out + 8, "Reluva PCM output", 32);
        cpu.write32(out + 40, 0x0fff); // Standard PCM formats at 11, 22 and 44 kHz.
        cpu.write16(out + 44, 2);
        cpu.write32(out + 48, 0x0c); // WAVECAPS_VOLUME | WAVECAPS_LRVOLUME
        return 0u;
    });
    add("waveOutGetID", 2, [this](Cpu &cpu) {
        if (!_state->device(cpu.arg(0)))
            return kInvalidHandle;
        if (!cpu.arg(1) || !cpu.valid(cpu.arg(1), 4))
            return kInvalidParameter;
        cpu.write32(cpu.arg(1), 0);
        return 0u;
    });
    add("waveOutPrepareHeader", 3, [this](Cpu &cpu) {
        if (!_state->device(cpu.arg(0)))
            return kInvalidHandle;
        if (!validHeader(cpu))
            return kInvalidParameter;
        const uint32_t flags = cpu.arg(1) + kHeaderFlags;
        cpu.write32(flags, cpu.read32(flags) | kPrepared);
        return 0u;
    });
    add("waveOutUnprepareHeader", 3, [this](Cpu &cpu) {
        if (!_state->device(cpu.arg(0)))
            return kInvalidHandle;
        if (!validHeader(cpu))
            return kInvalidParameter;
        const uint32_t flags = cpu.arg(1) + kHeaderFlags;
        if (cpu.read32(flags) & kInQueue)
            return kStillPlaying;
        cpu.write32(flags, cpu.read32(flags) & ~kPrepared);
        return 0u;
    });
    add("waveOutWrite", 3, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (!validHeader(cpu))
            return kInvalidParameter;
        const uint32_t header = cpu.arg(1);
        const uint32_t flags = cpu.read32(header + kHeaderFlags);
        if (!(flags & kPrepared))
            return kUnprepared;
        if (flags & kInQueue)
            return kStillPlaying;
        const uint32_t address = cpu.read32(header);
        const uint32_t length = cpu.read32(header + 4);
        const uint32_t bytesPerSample = uint32_t(dev->bits / 8);
        if (!length || length % (bytesPerSample * uint32_t(dev->channels)) || !address || !cpu.valid(address, length))
            return kInvalidParameter;
        auto sound = std::make_shared<audio::Sound>();
        sound->rate = dev->rate;
        sound->channels = dev->channels;
        sound->sourceBits = dev->bits;
        sound->samples.resize(length / bytesPerSample);
        const uint8_t *data = cpu.memory().data() + address;
        if (dev->bits == 16) {
            for (size_t i = 0; i < sound->samples.size(); ++i)
                sound->samples[i] = int16_t(readLE16(data + i * 2));
        } else {
            for (size_t i = 0; i < sound->samples.size(); ++i)
                sound->samples[i] = int16_t((int(data[i]) - 128) * 256);
        }
        cpu.write32(header + kHeaderFlags, (flags & ~kDone) | kInQueue);
        dev->pending.push_back(header);
        audio::SoundQueue::Loop loop;
        loop.begins = flags & kBeginLoop;
        loop.ends = flags & kEndLoop;
        loop.times = cpu.read32(header + kHeaderLoops);
        dev->queue->push(std::move(sound), 0, loop);
        return 0u;
    });
    add("waveOutSetVolume", 2, [this](Cpu &cpu) {
        if (!_state->isDevice(cpu.arg(0)))
            return kInvalidHandle;
        _state->lines->setVolume(SoundLines::kWave, cpu.arg(1));
        return 0u;
    });
    add("waveOutGetVolume", 2, [this](Cpu &cpu) {
        if (!_state->isDevice(cpu.arg(0)))
            return kInvalidHandle;
        if (!cpu.arg(1) || !cpu.valid(cpu.arg(1), 4))
            return kInvalidParameter;
        cpu.write32(cpu.arg(1), _state->lines->volume(SoundLines::kWave));
        return 0u;
    });
    for (const bool pause : {true, false})
        add(pause ? "waveOutPause" : "waveOutRestart", 1, [this, pause](Cpu &cpu) {
            const auto dev = _state->device(cpu.arg(0));
            if (!dev)
                return kInvalidHandle;
            _state->mixer->setPaused(dev->output, pause);
            return 0u;
        });
    add("waveOutBreakLoop", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        dev->queue->breakLoop();
        return 0u;
    });
    add("waveOutGetPosition", 3, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        // MMTIME: what kind of time, then the time.
        const uint32_t out = cpu.arg(1);
        if (!out || cpu.arg(2) < 8 || !cpu.valid(out, 8))
            return kInvalidParameter;
        const uint64_t frames = dev->queue->played();
        const uint32_t kind = cpu.read32(out);
        if (kind == kTimeMs) {
            cpu.write32(out + 4, uint32_t(frames * 1000 / uint32_t(dev->rate)));
        } else if (kind == kTimeSamples) {
            cpu.write32(out + 4, uint32_t(frames));
        } else {
            // A kind it doesn't keep becomes one it does.
            cpu.write32(out, kTimeBytes);
            cpu.write32(out + 4, uint32_t(frames) * uint32_t(dev->channels * dev->bits / 8));
        }
        return 0u;
    });
    for (const char *name : {"waveOutGetPitch", "waveOutSetPitch", "waveOutGetPlaybackRate", "waveOutSetPlaybackRate"})
        add(name, 2, [](Cpu &) { return kNotSupported; });
    add("waveOutMessage", 4, [](Cpu &) { return kNotSupported; });
    add("waveOutReset", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        _state->mixer->stop(dev->output);
        _state->start(*dev);
        std::deque<uint32_t> pending;
        pending.swap(dev->pending);
        for (uint32_t header : pending) {
            markDone(cpu, header);
            _state->messages.post(cpu, dev->callback, dev->handle, kDoneMessage, header);
        }
        return 0u;
    });
    add("waveOutClose", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (!dev->pending.empty())
            return kStillPlaying;
        _state->mixer->stop(dev->output);
        _state->devices.erase(dev->handle);
        _state->messages.post(cpu, dev->callback, dev->handle, kCloseMessage);
        _state->process.closeHandle(dev->handle);
        return 0u;
    });
    // There's nothing to record with.
    add("waveInGetNumDevs", 0, [](Cpu &) { return 0u; });
    add("waveInOpen", 6, [](Cpu &) { return kBadDevice; });
    add("waveInGetDevCapsA", 3, [](Cpu &) { return kBadDevice; });
    for (const auto &[name, arguments] :
         {std::pair("waveInPrepareHeader", 3), std::pair("waveInUnprepareHeader", 3), std::pair("waveInAddBuffer", 3),
          std::pair("waveInStart", 1), std::pair("waveInStop", 1), std::pair("waveInReset", 1),
          std::pair("waveInClose", 1), std::pair("waveInGetPosition", 3), std::pair("waveInGetID", 2),
          std::pair("waveInMessage", 4)})
        add(name, arguments, [](Cpu &) { return kInvalidHandle; });
}

WaveOut::~WaveOut() {
    for (const auto &[handle, dev] : _state->devices)
        _state->mixer->stop(dev->output);
}

} // namespace reluva::x86
