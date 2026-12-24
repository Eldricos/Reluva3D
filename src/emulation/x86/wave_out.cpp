// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/wave_out.h"

#include "audio/mixer.h"
#include "emulation/x86/driver_callback.h"
#include "emulation/x86/wave_playback.h"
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
    WaveDevice(audio::Mixer &mixer, const WavePlayback::Format &format, uint32_t volume)
        : playback(std::make_unique<WavePlayback>(mixer, format, volume)) {}
    std::unique_ptr<WavePlayback> playback; // null once closed: handles may keep the rest
    uint32_t handle = 0;
    DriverCallback callback;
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

    bool ready() const {
        return !notifications.empty() || std::any_of(devices.begin(), devices.end(), [](const auto &entry) {
            return entry.second->playback->hasFinished();
        });
    }

    void service(Cpu &cpu) {
        // The output thread only sees host PCM. Guest headers and callbacks belong to the emulated process.
        for (const auto &[handle, dev] : devices) {
            for (const uint32_t header : dev->playback->finished()) {
                markDone(cpu, header);
                notifications.push_back({dev, kDoneMessage, header});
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
        const WavePlayback::Format wanted = {cpu.read16(format), cpu.read16(format + 2), cpu.read32(format + 4),
                                             cpu.read16(format + 12), cpu.read16(format + 14)};
        if (!wanted.playable())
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
        auto dev = std::make_shared<WaveDevice>(*_state->mixer, wanted, _state->volume);
        dev->callback = callback;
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
        if (!length || !address || !cpu.valid(address, length))
            return kInvalidParameter;
        constexpr uint32_t kLoopCount = 20; // where dwLoops is
        if (!dev->playback->write(header, {cpu.memory().data() + address, length}, _state->all ? flags : 0,
                                  cpu.read32(header + kLoopCount)))
            return kInvalidParameter;
        cpu.write32(header + kHeaderFlags, (flags & ~kDone) | kInQueue);
        return 0u;
    });
    add("waveOutSetVolume", 2, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        dev->playback->setVolume(cpu.arg(1));
        return 0u;
    });
    add("waveOutReset", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        for (const uint32_t header : dev->playback->reset()) {
            markDone(cpu, header);
            _state->notifications.push_back({dev, kDoneMessage, header});
        }
        return 0u;
    });
    add("waveOutClose", 1, [this](Cpu &cpu) {
        const auto dev = _state->device(cpu.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (dev->playback->isBusy())
            return kStillPlaying;
        dev->playback.reset();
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
    add("waveOutPause", 1, [](Cpu &, WaveDevice &dev) {
        dev.playback->setPaused(true);
        return 0u;
    });
    add("waveOutRestart", 1, [](Cpu &, WaveDevice &dev) {
        dev.playback->setPaused(false);
        return 0u;
    });
    add("waveOutBreakLoop", 1, [](Cpu &, WaveDevice &dev) {
        dev.playback->breakLoop();
        return 0u;
    });
    // waveOutGetPosition(device, MMTIME, size): in samples or milliseconds
    // if it asks for them, else in bytes.
    add("waveOutGetPosition", 3, [](Cpu &cpu, WaveDevice &dev) {
        const uint32_t at = cpu.arg(1);
        if (cpu.arg(2) < 8 || !cpu.valid(at, 8))
            return kInvalidParameter;
        uint32_t kind = cpu.read32(at);
        const uint32_t value = dev.playback->position(kind);
        cpu.write32(at, kind);
        cpu.write32(at + 4, value);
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
            if (!dev || each == dev)
                each->playback->setVolume(cpu.arg(1));
        return 0u;
    });
    s->process.provideStdcall("WINMM.dll", "waveOutGetVolume", 2, [s, numbered](Cpu &cpu) {
        const auto dev = s->device(cpu.arg(0));
        if (!s->mixer || (!dev && !numbered(cpu.arg(0))))
            return kInvalidHandle;
        if (!cpu.valid(cpu.arg(1), 4))
            return kInvalidParameter;
        cpu.write32(cpu.arg(1), dev ? dev->playback->volume() : s->volume);
        return 0u;
    });
}

WaveOut::~WaveOut() {
    for (const auto &[handle, dev] : _state->devices)
        dev->playback.reset();
}

} // namespace reluva::x86
