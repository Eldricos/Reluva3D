// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wave_out.h"

#include "audio/mixer.h"
#include "common/bytes.h"
#include "emulation/x86/driver_callback.h"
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

struct WaveDevice : KernelObject {
    std::shared_ptr<audio::SoundQueue> queue;
    // The headers of each sound queued: more than one for a loop of several.
    std::deque<std::vector<uint32_t>> pending;
    // A loop whose last buffer hasn't been written yet.
    std::shared_ptr<audio::Sound> loop;
    std::vector<uint32_t> loopHeaders;
    uint32_t loopCount = 0;
    audio::SoundHandle output = audio::kNoSound;
    uint32_t handle = 0;
    DriverCallback callback;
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
    bool all = false;             // provideAll()
    uint32_t volume = 0xffffffff; // a new device's; with provideAll()

    State(Win32Process &process, audio::Mixer *mixer) : process(process), mixer(mixer) {}

    std::shared_ptr<WaveDevice> device(uint32_t handle) const {
        const auto found = devices.find(handle);
        return found != devices.end() ? found->second : nullptr;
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

    // Queues a buffer's sound. A loop's are joined into one, played when its
    // last is written, as often as its first says.
    void queue(const Cpu &cpu, WaveDevice &dev, uint32_t header, std::shared_ptr<audio::Sound> sound) const {
        constexpr uint32_t kLoopCount = 20; // where dwLoops is
        constexpr uint32_t kBeginLoop = 4;
        constexpr uint32_t kEndLoop = 8;
        const uint32_t flags = all ? cpu.read32(header + kHeaderFlags) : 0;
        if (flags & kBeginLoop && !dev.loop) {
            dev.loop = sound;
            dev.loopCount = std::max(1u, cpu.read32(header + kLoopCount));
        } else if (dev.loop) {
            dev.loop->samples.insert(dev.loop->samples.end(), sound->samples.begin(), sound->samples.end());
        } else {
            dev.pending.push_back({header});
            dev.queue->push(std::move(sound), 0);
            return;
        }
        dev.loopHeaders.push_back(header);
        if (flags & kEndLoop) {
            dev.pending.push_back(std::exchange(dev.loopHeaders, {}));
            dev.queue->push(std::exchange(dev.loop, nullptr), 0, dev.loopCount - 1);
        }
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
                for (const uint32_t header : dev->pending.front()) {
                    markDone(cpu, header);
                    notifications.push_back({dev, kDoneMessage, header});
                }
                dev->pending.pop_front();
            }
        }
        while (!notifications.empty()) {
            auto item = std::move(notifications.front());
            notifications.pop_front();
            item.device->callback.call(process, cpu, item.device->handle, item.message, item.header);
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
        const DriverCallback callback{flags & DriverCallback::kMask, cpu.arg(3), cpu.arg(4)};
        if (!out || !cpu.valid(out, 4) || !callback.valid())
            return kInvalidParameter;
        auto dev = std::make_shared<WaveDevice>();
        dev->rate = int(rate);
        dev->channels = channels;
        dev->bits = bits;
        dev->callback = callback;
        dev->volume = _state->volume;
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
        _state->queue(cpu, *dev, header, std::move(sound));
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
    add("waveOutReset", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        _state->mixer->stop(dev->output);
        _state->start(*dev);
        std::deque<std::vector<uint32_t>> pending;
        pending.swap(dev->pending);
        pending.push_back(std::exchange(dev->loopHeaders, {}));
        dev->loop = nullptr;
        for (const std::vector<uint32_t> &headers : pending)
            for (const uint32_t header : headers) {
                markDone(cpu, header);
                _state->notifications.push_back({dev, kDoneMessage, header});
            }
        return 0u;
    });
    add("waveOutClose", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (!dev->pending.empty() || dev->loop)
            return kStillPlaying;
        _state->mixer->stop(dev->output);
        _state->devices.erase(dev->handle);
        _state->notifications.push_back({dev, kCloseMessage, 0});
        _state->process.closeHandle(dev->handle);
        return 0u;
    });
}

void WaveOut::provideAll() {
    State *s = _state.get();
    s->all = true;
    const auto add = [s](const char *name, int arguments, std::function<uint32_t(Cpu &, WaveDevice &)> function) {
        s->process.provideStdcall("WINMM.dll", name, arguments, [s, function = std::move(function)](Cpu &cpu) {
            const auto dev = s->device(cpu.arg(0));
            return dev ? function(cpu, *dev) : kInvalidHandle;
        });
    };
    add("waveOutPause", 1, [s](Cpu &, WaveDevice &dev) {
        s->mixer->setPaused(dev.output, true);
        return 0u;
    });
    add("waveOutRestart", 1, [s](Cpu &, WaveDevice &dev) {
        s->mixer->setPaused(dev.output, false);
        return 0u;
    });
    add("waveOutBreakLoop", 1, [](Cpu &, WaveDevice &dev) {
        dev.queue->endRepeats();
        return 0u;
    });
    // waveOutGetPosition(device, MMTIME, size): in samples or milliseconds
    // if it asks for them, else in bytes.
    add("waveOutGetPosition", 3, [](Cpu &cpu, WaveDevice &dev) {
        constexpr uint32_t kMs = 1;
        constexpr uint32_t kSamples = 2;
        constexpr uint32_t kBytes = 4;
        const uint32_t at = cpu.arg(1);
        if (cpu.arg(2) < 8 || !cpu.valid(at, 8))
            return kInvalidParameter;
        const auto frames = uint64_t(dev.queue->played());
        const uint32_t kind = cpu.read32(at);
        const uint64_t value = kind == kMs        ? frames * 1000 / uint64_t(dev.rate)
                               : kind == kSamples ? frames
                                                  : frames * uint64_t(dev.channels * dev.bits / 8);
        cpu.write32(at, kind == kMs || kind == kSamples ? kind : kBytes);
        cpu.write32(at + 4, uint32_t(value));
        return 0u;
    });
    for (const char *name : {"waveOutGetPitch", "waveOutSetPitch", "waveOutGetPlaybackRate", "waveOutSetPlaybackRate"})
        add(name, 2, [](Cpu &, WaveDevice &) { return 8u; }); // MMSYSERR_NOTSUPPORTED
    // The volume of a device by its handle, or by its number: that of any open, and of the next.
    const auto numbered = [](uint32_t device) { return device == 0 || device == 0xffffffff; };
    s->process.provideStdcall("WINMM.dll", "waveOutSetVolume", 2, [s, numbered](Cpu &cpu) {
        const auto dev = s->device(cpu.arg(0));
        if (!s->mixer || (!dev && !numbered(cpu.arg(0))))
            return kInvalidHandle;
        if (!dev)
            s->volume = cpu.arg(1);
        for (const auto &[handle, each] : s->devices)
            if (!dev || each == dev) {
                each->volume = cpu.arg(1);
                s->setVolume(*each);
            }
        return 0u;
    });
    s->process.provideStdcall("WINMM.dll", "waveOutGetVolume", 2, [s, numbered](Cpu &cpu) {
        const auto dev = s->device(cpu.arg(0));
        if (!s->mixer || (!dev && !numbered(cpu.arg(0))))
            return kInvalidHandle;
        if (!cpu.valid(cpu.arg(1), 4))
            return kInvalidParameter;
        cpu.write32(cpu.arg(1), dev ? dev->volume : s->volume);
        return 0u;
    });
}

WaveOut::~WaveOut() {
    for (const auto &[handle, dev] : _state->devices)
        _state->mixer->stop(dev->output);
}

} // namespace reluva::x86
