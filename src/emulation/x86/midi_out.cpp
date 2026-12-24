// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Constants, structures and errors as Microsoft's mmeapi.h has them, and
// the functions as its documentation describes them.

#include "emulation/x86/midi_out.h"

#include "audio/midi.h"
#include "audio/mixer.h"
#include "emulation/x86/multimedia_device.h"
#include "emulation/x86/sound_lines.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kOk = 0;
constexpr uint32_t kBadDevice = 2;
constexpr uint32_t kInvalidHandle = 5;
constexpr uint32_t kNoDriver = 6;
constexpr uint32_t kNotSupported = 8;
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kUnprepared = 64;
constexpr uint32_t kStillPlaying = 65;

constexpr uint32_t kMapper = 0xffffffff;

// MIDIHDR, as programs for Windows 3.1 have it: up to `reserved`. A
// stream's has dwOffset too.
constexpr uint32_t kHeaderSize = 28;
constexpr uint32_t kStreamHeaderSize = 32;
constexpr uint32_t kHeaderLength = 4;
constexpr uint32_t kHeaderRecorded = 8;
constexpr uint32_t kHeaderFlags = 16;
constexpr uint32_t kHeaderOffset = 28;
constexpr uint32_t kDone = 1;
constexpr uint32_t kPrepared = 2;
constexpr uint32_t kInQueue = 4;
constexpr uint32_t kIsStream = 8;

constexpr uint32_t kOpenMessage = 0x3c7;
constexpr uint32_t kCloseMessage = 0x3c8;
constexpr uint32_t kDoneMessage = 0x3c9;
constexpr uint32_t kPositionMessage = 0x3ca;

// A stream's events: the type in the top byte.
constexpr uint32_t kLongEvent = 0x80000000;
constexpr uint32_t kEventCallback = 0x40000000;
constexpr uint32_t kShortMessage = 0;
constexpr uint32_t kTempo = 1;
constexpr uint32_t kLongMessage = 0;
constexpr uint32_t kLongestBuffer = 0x10000;

constexpr uint32_t kPropertySet = 0x80000000;
constexpr uint32_t kPropertyGet = 0x40000000;
constexpr uint32_t kPropertyTimeDivision = 1;
constexpr uint32_t kPropertyTempo = 2;

// MMTIME's kinds.
constexpr uint32_t kTimeMs = 1;
constexpr uint32_t kTimeMidi = 0x10;
constexpr uint32_t kTimeTicks = 0x20;

struct MidiDevice : KernelObject {
    std::shared_ptr<audio::GeneralMidiSynth> synth;
    audio::SoundHandle output = audio::kNoSound;
    uint32_t handle = 0;
    DeviceCallback callback;
    uint32_t status = 0; // the last message's, for those that leave it out

    // A stream's: its buffers, and where it is in the first.
    bool stream = false;
    std::deque<uint32_t> buffers;
    uint32_t offset = 0;
    uint32_t division = 96;  // ticks a quarter note, or SMPTE's
    uint32_t tempo = 500000; // microseconds a quarter note
    bool running = false;
    double startedAt = 0; // on the process's clock
    double playedMs = 0;  // up to when it was last started, stopped or run dry
    double eventMs = 0;   // when its last event was played
    uint64_t eventTick = 0;

    double msPerTick() const {
        if (division & 0x8000) {
            const uint32_t frames = 256 - (division >> 8 & 0xff);
            return 1000.0 / std::max(1u, frames * (division & 0xff));
        }
        return tempo / 1000.0 / std::max(1u, division);
    }
};

using Device = std::shared_ptr<MidiDevice>;

} // namespace

struct MidiOut::State {
    Win32Process &process;
    audio::Mixer &mixer;
    std::shared_ptr<const audio::MidiInstruments> instruments;
    DeviceMessages messages;
    std::map<uint32_t, Device> devices;
    std::shared_ptr<SoundLines> lines;

    State(Win32Process &p, audio::Mixer &m, std::shared_ptr<const audio::MidiInstruments> i,
          std::shared_ptr<SoundLines> l)
        : process(p), mixer(m), instruments(std::move(i)), messages(p, "midiOut callbacks"), lines(std::move(l)) {
        lines->onChange([this](SoundLines::Line, bool) {
            for (const auto &[handle, d] : devices)
                applyVolume(*d);
        });
        messages.due = [this] {
            return std::any_of(devices.begin(), devices.end(), [this](const auto &d) { return eventDue(*d.second); });
        };
        messages.work = [this](Cpu &cpu) { playStreams(cpu); };
    }

    double now() const { return process.milliseconds ? process.milliseconds() : 0; }
    Device device(uint32_t handle) const {
        const auto found = devices.find(handle);
        return found != devices.end() ? found->second : nullptr;
    }
    Device stream(uint32_t handle) const {
        Device d = device(handle);
        return d && d->stream ? d : nullptr;
    }
    // Volume and capabilities may be asked of the device's number too.
    bool isDevice(uint32_t handleOrId) const {
        return handleOrId == 0 || handleOrId == kMapper || devices.count(handleOrId);
    }
    void applyVolume(MidiDevice &d) const {
        const auto [left, right] = lines->gains(SoundLines::kMidi);
        d.synth->setVolume(left, right);
    }

    uint32_t open(Cpu &cpu, uint32_t out, uint32_t callback, uint32_t instance, uint32_t flags, bool stream) {
        auto d = std::make_shared<MidiDevice>();
        if (!out || !cpu.valid(out, 4) || !d->callback.set(flags, callback, instance))
            return kInvalidParameter;
        if (stream && (!process.hostThreads() || !process.currentThread()))
            return kNoDriver;
        d->stream = stream;
        d->synth = std::make_shared<audio::GeneralMidiSynth>(instruments, [this] { return now(); });
        applyVolume(*d);
        d->output = mixer.playOutput(d->synth, audio::SoundType::kMusic);
        d->handle = process.addHandle(d);
        devices.emplace(d->handle, d);
        cpu.write32(out, d->handle);
        messages.start(cpu);
        messages.post(cpu, d->callback, d->handle, kOpenMessage);
        return kOk;
    }
    void close(Cpu &cpu, const Device &d) {
        mixer.stop(d->output);
        devices.erase(d->handle);
        messages.post(cpu, d->callback, d->handle, kCloseMessage);
        process.closeHandle(d->handle);
    }

    void finish(Cpu &cpu, const MidiDevice &d, uint32_t header) {
        if (!cpu.valid(header, kHeaderSize))
            return;
        cpu.write32(header + kHeaderFlags, (cpu.read32(header + kHeaderFlags) & ~kInQueue) | kDone);
        messages.post(cpu, d.callback, d.handle, kDoneMessage, header);
    }
    // Every note off, and a stream's buffers given back.
    void reset(Cpu &cpu, MidiDevice &d) {
        d.synth->clear(now());
        std::deque<uint32_t> left;
        left.swap(d.buffers);
        for (const uint32_t header : left)
            finish(cpu, d, header);
        d.running = false;
        d.offset = 0;
        d.playedMs = d.eventMs = 0;
        d.eventTick = 0;
    }

    double position(const MidiDevice &d) const { return d.playedMs + (d.running ? now() - d.startedAt : 0); }
    void setRunning(MidiDevice &d, bool running) const {
        d.playedMs = position(d);
        d.startedAt = now();
        d.running = running;
    }
    // When the next event is to play; false if there's none.
    static bool nextEvent(const Cpu &cpu, const MidiDevice &d, double &ms) {
        if (d.buffers.empty())
            return false;
        const uint32_t header = d.buffers.front();
        const uint32_t at = cpu.read32(header) + d.offset;
        ms = d.eventMs;
        if (d.offset + 12 <= cpu.read32(header + kHeaderRecorded))
            ms += cpu.read32(at) * d.msPerTick();
        return true;
    }
    bool eventDue(const MidiDevice &d) const {
        double ms = 0;
        return d.running && nextEvent(process.cpu(), d, ms) && ms <= position(d);
    }

    void playStreams(Cpu &cpu) {
        const std::map<uint32_t, Device> all = devices;
        for (const auto &[handle, d] : all)
            while (eventDue(*d))
                playEvent(cpu, *d);
    }
    // Plays the next event, or gives back a buffer that has no more.
    void playEvent(Cpu &cpu, MidiDevice &d) {
        const uint32_t header = d.buffers.front();
        const uint32_t size = cpu.read32(header + kHeaderRecorded);
        if (d.offset + 12 > size) {
            d.buffers.pop_front();
            d.offset = 0;
            finish(cpu, d, header);
            if (d.buffers.empty())
                runDry(d);
            return;
        }
        const uint32_t from = d.offset;
        const uint32_t at = cpu.read32(header) + from;
        const uint32_t delta = cpu.read32(at);
        const uint32_t event = cpu.read32(at + 8);
        d.eventMs += delta * d.msPerTick();
        d.eventTick += delta;
        d.offset += 12;
        const double when = d.startedAt + d.eventMs - d.playedMs;
        const uint32_t type = event >> 24 & 0x3f;
        if (event & kLongEvent) {
            const uint32_t length = std::min(event & 0xffffff, size - d.offset);
            if (type == kLongMessage && length)
                sendExclusive(cpu, d, at + 12, length, when);
            d.offset += (length + 3) & ~3u;
        } else if (type == kShortMessage) {
            sendShort(d, event & 0xffffff, when);
        } else if (type == kTempo) {
            d.tempo = std::max(event & 0xffffff, 1u);
        }
        if (event & kEventCallback) {
            cpu.write32(header + kHeaderOffset, from);
            messages.post(cpu, d.callback, d.handle, kPositionMessage, header);
        }
    }
    // With nothing left to play, the stream's time waits for more.
    void runDry(MidiDevice &d) const {
        d.playedMs = d.eventMs;
        d.startedAt = now();
    }

    static void sendShort(MidiDevice &d, uint32_t message, double when) {
        if ((message & 0xff) < 0x80) // running status: the data alone
            message = message << 8 | d.status;
        else if ((message & 0xff) < 0xf0)
            d.status = message & 0xff;
        d.synth->send(message, when);
    }
    static void sendExclusive(Cpu &cpu, MidiDevice &d, uint32_t address, uint32_t length, double when) {
        if (!cpu.valid(address, length))
            return;
        const uint8_t *bytes = cpu.bytes() + address;
        d.synth->sendExclusive({bytes, bytes + length}, when);
    }

    void provide(Win32Process &p);
    void provideStreams(Win32Process &p);
};

void MidiOut::State::provide(Win32Process &p) {
    const auto add = [&p](const char *name, int arguments, std::function<uint32_t(Cpu &)> function) {
        p.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    // A function of an open device.
    const auto addFor = [&](const char *name, int arguments, std::function<uint32_t(Cpu &, const Device &)> function) {
        add(name, arguments, [this, function = std::move(function)](Cpu &c) {
            const Device d = device(c.arg(0));
            return d ? function(c, d) : kInvalidHandle;
        });
    };
    // And of a MIDIHDR for it.
    const auto addForHeader = [&](const char *name, std::function<uint32_t(Cpu &, const Device &, uint32_t)> function) {
        addFor(name, 3, [function = std::move(function)](Cpu &c, const Device &d) {
            const uint32_t header = c.arg(1);
            if (!header || c.arg(2) < kHeaderSize || !c.valid(header, kHeaderSize) || !c.read32(header) ||
                !c.valid(c.read32(header), c.read32(header + kHeaderLength)))
                return kInvalidParameter;
            return function(c, d, header);
        });
    };

    add("midiOutGetNumDevs", 0, [](Cpu &) { return 1u; });
    add("midiOutGetDevCapsA", 3, [this](Cpu &c) {
        // MIDIOUTCAPSA: maker, product, version, name, technology, voices,
        // notes, channels, support.
        constexpr uint32_t kSize = 52;
        constexpr uint16_t kMapper = 5;
        constexpr uint16_t kSoftwareSynth = 7;
        constexpr uint32_t kSupport = 0x1 | 0x2 | 0x8; // volume, left and right, streams
        if (!isDevice(c.arg(0)))
            return kBadDevice;
        const uint32_t out = c.arg(1);
        const uint32_t size = std::min(c.arg(2), kSize);
        if (!out || !c.valid(out, size))
            return kInvalidParameter;
        const uint32_t whole = process.memory().alloc(kSize);
        c.write32(whole + 4, 0x0100);
        c.writeString(whole + 8, "Reluva MIDI synthesizer", 32);
        c.write16(whole + 40, c.arg(0) == 0xffffffff ? kMapper : kSoftwareSynth);
        c.write16(whole + 42, 64);
        c.write16(whole + 44, 64);
        c.write16(whole + 46, 0xffff);
        c.write32(whole + 48, kSupport);
        std::copy_n(c.memory().begin() + whole, size, c.memory().begin() + out);
        process.memory().free(whole);
        return kOk;
    });
    add("midiOutOpen", 5, [this](Cpu &c) {
        if (c.arg(1) != 0 && c.arg(1) != kMapper)
            return kBadDevice;
        return open(c, c.arg(0), c.arg(2), c.arg(3), c.arg(4), false);
    });
    addFor("midiOutClose", 1, [this](Cpu &c, const Device &d) {
        if (!d->buffers.empty())
            return kStillPlaying;
        close(c, d);
        return kOk;
    });
    addFor("midiOutShortMsg", 2, [this](Cpu &c, const Device &d) {
        sendShort(*d, c.arg(1) & 0xffffff, now());
        return kOk;
    });
    addForHeader("midiOutLongMsg", [this](Cpu &c, const Device &d, uint32_t header) {
        const uint32_t flags = c.read32(header + kHeaderFlags);
        if (!(flags & kPrepared))
            return kUnprepared;
        if (flags & kInQueue)
            return kStillPlaying;
        if (const uint32_t length = c.read32(header + kHeaderLength))
            sendExclusive(c, *d, c.read32(header), length, now());
        finish(c, *d, header);
        return kOk;
    });
    addForHeader("midiOutPrepareHeader", [](Cpu &c, const Device &, uint32_t header) {
        const uint32_t flags = header + kHeaderFlags;
        if (c.read32(header + kHeaderLength) > kLongestBuffer)
            return kInvalidParameter;
        c.write32(flags, (c.read32(flags) | kPrepared) & ~kDone);
        return kOk;
    });
    addForHeader("midiOutUnprepareHeader", [](Cpu &c, const Device &, uint32_t header) {
        const uint32_t flags = header + kHeaderFlags;
        if (c.read32(flags) & kInQueue)
            return kStillPlaying;
        c.write32(flags, c.read32(flags) & ~kPrepared);
        return kOk;
    });
    addFor("midiOutReset", 1, [this](Cpu &c, const Device &d) {
        reset(c, *d);
        return kOk;
    });
    add("midiOutSetVolume", 2, [this](Cpu &c) {
        if (!isDevice(c.arg(0)))
            return kInvalidHandle;
        lines->setVolume(SoundLines::kMidi, c.arg(1));
        return kOk;
    });
    add("midiOutGetVolume", 2, [this](Cpu &c) {
        if (!isDevice(c.arg(0)))
            return kInvalidHandle;
        if (!c.arg(1) || !c.valid(c.arg(1), 4))
            return kInvalidParameter;
        c.write32(c.arg(1), lines->volume(SoundLines::kMidi));
        return kOk;
    });
    addFor("midiOutGetID", 2, [](Cpu &c, const Device &) {
        if (!c.arg(1) || !c.valid(c.arg(1), 4))
            return kInvalidParameter;
        c.write32(c.arg(1), 0);
        return kOk;
    });
    // MIDICAPS_CACHE isn't among the capabilities: nothing needs caching.
    addFor("midiOutCachePatches", 4, [](Cpu &, const Device &) { return kNotSupported; });
    addFor("midiOutCacheDrumPatches", 4, [](Cpu &, const Device &) { return kNotSupported; });
}

void MidiOut::State::provideStreams(Win32Process &p) {
    const auto addFor = [&](const char *name, int arguments, std::function<uint32_t(Cpu &, const Device &)> function) {
        p.provideStdcall("WINMM.dll", name, arguments, [this, function = std::move(function)](Cpu &c) {
            const Device d = stream(c.arg(0));
            return d ? function(c, d) : kInvalidHandle;
        });
    };
    // midiStreamOpen(stream, device number, 1, callback, instance, flags)
    p.provideStdcall("WINMM.dll", "midiStreamOpen", 6, [this](Cpu &c) {
        if (!c.arg(1) || !c.valid(c.arg(1), 4) || c.arg(2) != 1)
            return kInvalidParameter;
        const uint32_t id = c.read32(c.arg(1));
        if (id != 0 && id != kMapper)
            return kBadDevice;
        c.write32(c.arg(1), 0);
        return open(c, c.arg(0), c.arg(3), c.arg(4), c.arg(5), true);
    });
    addFor("midiStreamClose", 1, [this](Cpu &c, const Device &d) {
        reset(c, *d);
        close(c, d);
        return kOk;
    });
    addFor("midiStreamOut", 3, [this](Cpu &c, const Device &d) {
        const uint32_t header = c.arg(1);
        if (!header || c.arg(2) < kStreamHeaderSize || !c.valid(header, kStreamHeaderSize) ||
            c.read32(header + kHeaderRecorded) > c.read32(header + kHeaderLength) ||
            (c.read32(header + kHeaderRecorded) & 3) || !c.valid(c.read32(header), c.read32(header + kHeaderRecorded)))
            return kInvalidParameter;
        const uint32_t flags = c.read32(header + kHeaderFlags);
        if (!(flags & kPrepared))
            return kUnprepared;
        if (flags & kInQueue)
            return kStillPlaying;
        c.write32(header + kHeaderFlags, (flags & ~kDone) | kInQueue | kIsStream);
        if (d->buffers.empty())
            runDry(*d);
        d->buffers.push_back(header);
        return kOk;
    });
    addFor("midiStreamRestart", 1, [this](Cpu &, const Device &d) {
        if (!d->running)
            setRunning(*d, true);
        return kOk;
    });
    addFor("midiStreamPause", 1, [this](Cpu &, const Device &d) {
        if (d->running)
            setRunning(*d, false);
        return kOk;
    });
    addFor("midiStreamStop", 1, [this](Cpu &c, const Device &d) {
        reset(c, *d);
        return kOk;
    });
    // MIDIPROPTIMEDIV and MIDIPROPTEMPO: the size, and the number.
    addFor("midiStreamProperty", 3, [](Cpu &c, const Device &d) {
        const uint32_t data = c.arg(1);
        const uint32_t which = c.arg(2) & 0xffff;
        if (!data || !c.valid(data, 8) || c.read32(data) < 8 ||
            (which != kPropertyTimeDivision && which != kPropertyTempo))
            return kInvalidParameter;
        uint32_t &value = which == kPropertyTempo ? d->tempo : d->division;
        if (c.arg(2) & kPropertySet) {
            // The division only while it's stopped.
            if (!c.read32(data + 4) || (which == kPropertyTimeDivision && d->running))
                return kInvalidParameter;
            value = c.read32(data + 4);
        } else if (c.arg(2) & kPropertyGet) {
            c.write32(data + 4, value);
        } else {
            return kInvalidParameter;
        }
        return kOk;
    });
    addFor("midiStreamPosition", 3, [this](Cpu &c, const Device &d) {
        const uint32_t time = c.arg(1);
        if (!time || c.arg(2) < 8 || !c.valid(time, 8))
            return kInvalidParameter;
        const bool dry = d->buffers.empty();
        const double ms = dry ? d->eventMs : position(*d);
        const double ticks = double(d->eventTick) + std::max(ms - d->eventMs, 0.0) / d->msPerTick();
        const uint32_t kind = c.read32(time);
        if (kind == kTimeTicks) {
            c.write32(time + 4, uint32_t(ticks));
        } else if (kind == kTimeMidi && !(d->division & 0x8000)) {
            // The song pointer: sixteenth notes.
            c.write32(time + 4, uint32_t(ticks * 4 / std::max(1u, d->division)));
        } else {
            c.write32(time, kTimeMs);
            c.write32(time + 4, uint32_t(ms));
        }
        return kOk;
    });
}

MidiOut::MidiOut(Win32Process &process, audio::Mixer &mixer, std::shared_ptr<const audio::MidiInstruments> instruments,
                 std::shared_ptr<SoundLines> lines)
    : _s(std::make_unique<State>(process, mixer, std::move(instruments), orOwnLines(std::move(lines)))) {
    _s->provide(process);
    _s->provideStreams(process);
}

MidiOut::~MidiOut() {
    for (const auto &[handle, d] : _s->devices)
        _s->mixer.stop(d->output);
}

} // namespace reluva::x86
