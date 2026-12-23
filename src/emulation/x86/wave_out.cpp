// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wave_out.h"

#include "audio/mixer.h"
#include "common/bytes.h"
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
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kBadFormat = 32;
constexpr uint32_t kStillPlaying = 33;
constexpr uint32_t kUnprepared = 34;

constexpr uint32_t kHeaderSize = 32;
constexpr uint32_t kHeaderFlags = 16;
constexpr uint32_t kDone = 1;
constexpr uint32_t kPrepared = 2;
constexpr uint32_t kInQueue = 16;
constexpr uint32_t kOpenMessage = 0x3bb;
constexpr uint32_t kCloseMessage = 0x3bc;
constexpr uint32_t kDoneMessage = 0x3bd;
constexpr uint32_t kCallbackWindow = 0x10000;
constexpr uint32_t kCallbackFunction = 0x30000;
constexpr uint32_t kCallbackEvent = 0x50000;

struct WaveDevice : KernelObject {
    std::shared_ptr<audio::SoundQueue> queue;
    std::deque<uint32_t> pending;
    audio::SoundHandle output = audio::kNoSound;
    uint32_t handle = 0;
    uint32_t callbackType = 0;
    uint32_t callback = 0;
    uint32_t instance = 0;
    uint32_t volume = 0xffffffff;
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
    struct Notification {
        std::shared_ptr<WaveDevice> device;
        uint32_t message;
        uint32_t header;
    };

    Win32Process &process;
    audio::Mixer *mixer;
    std::map<uint32_t, std::shared_ptr<WaveDevice>> devices;
    std::deque<Notification> notifications;
    bool workerStarted = false;

    State(Win32Process &process, audio::Mixer *mixer) : process(process), mixer(mixer) {}

    std::shared_ptr<WaveDevice> device(uint32_t handle) const {
        const auto found = devices.find(handle);
        return found != devices.end() ? found->second : nullptr;
    }

    void notify(Cpu &cpu, const WaveDevice &dev, uint32_t message, uint32_t header = 0) {
        if (dev.callbackType == kCallbackFunction) {
            uint32_t ignored = 0;
            if (Error error = cpu.call(dev.callback, {dev.handle, message, dev.instance, header, 0}, ignored))
                cpu.abort(error.message);
        } else if (dev.callbackType == kCallbackWindow) {
            process.postMessage(dev.callback, message, dev.handle, header);
        } else if (dev.callbackType == kCallbackEvent) {
            process.setEvent(dev.callback);
        }
    }

    void setVolume(const WaveDevice &dev) const {
        const int left = int(dev.volume & 0xffff);
        const int right = int(dev.volume >> 16);
        const int peak = std::max(left, right);
        mixer->setVolume(dev.output, peak * audio::kMaxVolume / 65535);
        mixer->setPan(dev.output, peak ? (right - left) * audio::kMaxPan / peak : 0);
    }

    void start(WaveDevice &dev) const {
        dev.queue = std::make_shared<audio::SoundQueue>();
        dev.output = mixer->playOutput(dev.queue, audio::SoundType::kEffects);
        setVolume(dev);
    }

    bool ready() const {
        return !notifications.empty() || std::any_of(devices.begin(), devices.end(), [](const auto &entry) {
            const auto &dev = *entry.second;
            return !dev.pending.empty() && dev.pending.size() > dev.queue->queued();
        });
    }

    void service(Cpu &cpu) {
        // The output thread only sees host PCM. Guest headers and callbacks belong to the emulated process.
        for (const auto &[handle, dev] : devices) {
            const size_t queued = dev->queue->queued();
            while (dev->pending.size() > queued) {
                const uint32_t header = dev->pending.front();
                dev->pending.pop_front();
                markDone(cpu, header);
                notifications.push_back({dev, kDoneMessage, header});
            }
        }
        while (!notifications.empty()) {
            auto item = std::move(notifications.front());
            notifications.pop_front();
            notify(cpu, *item.device, item.message, item.header);
        }
    }

    void startWorker(Cpu &cpu) {
        if (workerStarted)
            return;
        workerStarted = true;
        // Miles may suspend the calling thread from WOM_DONE (MSS32.DLL+0x98c0).
        process.createThread(
            [this, &cpu] {
                while (process.wait([this] { return ready(); }, 0xffffffff) && !process.ending())
                    service(cpu);
                return 0u;
            },
            false, "waveOut callbacks");
    }
};

WaveOut::WaveOut(Win32Process &process, audio::Mixer *mixer) : _state(std::make_unique<State>(process, mixer)) {
    const auto add = [&process](const char *name, int arguments, Cpu::Native function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    add("waveOutGetNumDevs", 0, [mixer](Cpu &) { return mixer ? 1u : 0u; });
    add("waveOutOpen", 6, [this](Cpu &cpu) {
        constexpr uint32_t kMapper = 0xffffffff;
        constexpr uint32_t kFormatQuery = 1;
        constexpr uint32_t kCallbackMask = 0x70000;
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
        const uint32_t callbackType = flags & kCallbackMask;
        if (!out || !cpu.valid(out, 4) || (callbackType && !cpu.arg(3)) ||
            (callbackType && callbackType != kCallbackFunction && callbackType != kCallbackWindow &&
             callbackType != kCallbackEvent))
            return kInvalidParameter;
        auto dev = std::make_shared<WaveDevice>();
        dev->rate = int(rate);
        dev->channels = channels;
        dev->bits = bits;
        dev->callbackType = callbackType;
        dev->callback = cpu.arg(3);
        dev->instance = cpu.arg(4);
        _state->start(*dev);
        dev->handle = _state->process.addHandle(dev);
        _state->devices.emplace(dev->handle, dev);
        cpu.write32(out, dev->handle);
        _state->notifications.push_back({dev, kOpenMessage, 0});
        _state->startWorker(cpu);
        return 0u;
    });
    add("waveOutGetDevCapsA", 3, [this](Cpu &cpu) {
        if (!_state->mixer)
            return kNoDriver;
        if (cpu.arg(0) && cpu.arg(0) != 0xffffffff && !_state->device(cpu.arg(0)))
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
        dev->queue->push(std::move(sound), 0);
        return 0u;
    });
    add("waveOutSetVolume", 2, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        dev->volume = cpu.arg(1);
        _state->setVolume(*dev);
        return 0u;
    });
    // waveOutPause and waveOutRestart: the device's output held where it is,
    // its buffers still queued, then let go.
    add("waveOutPause", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        _state->mixer->setPaused(dev->output, true);
        return 0u;
    });
    add("waveOutRestart", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        _state->mixer->setPaused(dev->output, false);
        return 0u;
    });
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
            _state->notifications.push_back({dev, kDoneMessage, header});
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
        _state->notifications.push_back({dev, kCloseMessage, 0});
        _state->process.closeHandle(dev->handle);
        return 0u;
    });
}

WaveOut::~WaveOut() {
    for (const auto &[handle, dev] : _state->devices)
        _state->mixer->stop(dev->output);
}

} // namespace reluva::x86
