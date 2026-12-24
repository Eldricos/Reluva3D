// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// midiOut and midiStream, as Microsoft's multimedia documentation has them.

#include "emulation/x86/midi_out.h"

#include "audio/fm_synth.h"
#include "common/bytes.h"
#include "emulation/x86/driver_callback.h"
#include "emulation/x86/win32.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kBadDevice = 2;
constexpr uint32_t kInvalidHandle = 5;
constexpr uint32_t kNoDriver = 6;
constexpr uint32_t kNotSupported = 8;
constexpr uint32_t kInvalidParameter = 11;
constexpr uint32_t kUnprepared = 64;
constexpr uint32_t kStillPlaying = 65;

// MIDIHDR: the data, its size, how much of it is used, the program's own
// number, the flags; and, for streams, how far in an event's callback is.
constexpr uint32_t kHeaderSize = 28;
constexpr uint32_t kHeaderUsed = 8;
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

// MMTIME's kinds.
constexpr uint32_t kTimeMs = 1;
constexpr uint32_t kTimeTicks = 0x20;

constexpr uint32_t kLargestStreamBuffer = 64 << 10;

// An event of a stream, and the ticks since the one before.
struct StreamEvent {
    enum class Kind { kMessage, kTempo, kNothing, kReset };
    uint32_t delta = 0;
    Kind kind = Kind::kNothing;
    uint32_t value = 0;
    bool callback = false;
    uint32_t offset = 0; // in its buffer
};

struct StreamBuffer {
    uint32_t header = 0;
    std::vector<StreamEvent> events;
};

bool isResetMessage(std::span<const uint8_t> data) {
    // General MIDI's own "on" message, to any device.
    return data.size() == 6 && data[0] == 0xf0 && data[1] == 0x7e && data[3] == 9 && data[4] == 1 && data[5] == 0xf7;
}

// A device's synthesizer, and a stream's buffers played on it: read() runs
// on the audio thread, the rest on the program's.
class SynthOutput : public audio::OutputStream {
public:
    // What a stream has to tell its program: a buffer played, or an event reached.
    struct Notice {
        uint32_t message;
        uint32_t header;
        uint32_t offset;
    };

    explicit SynthOutput(audio::MidiPlayer::MakeSynth make) : _make(std::move(make)) {}

    void send(uint32_t message) {
        const std::lock_guard lock(_mutex);
        _messages.push_back({0, StreamEvent::Kind::kMessage, message});
    }
    void reset() {
        const std::lock_guard lock(_mutex);
        _messages.push_back({0, StreamEvent::Kind::kReset});
    }
    // Every note let go, and the pedals.
    void silence() {
        const std::lock_guard lock(_mutex);
        letGo();
    }
    void push(StreamBuffer buffer) {
        const std::lock_guard lock(_mutex);
        _buffers.push_back(std::move(buffer));
    }
    void setRunning(bool running) {
        const std::lock_guard lock(_mutex);
        if (_running && !running)
            letGo();
        _running = running;
    }
    // Stopped, with the buffers not played yet handed back.
    void stop() {
        const std::lock_guard lock(_mutex);
        _running = false;
        letGo();
        for (const StreamBuffer &b : _buffers)
            _notices.push_back({kDoneMessage, b.header, 0});
        _buffers.clear();
        _next = 0;
        _waited = 0;
        _ticks = 0;
        _seconds = 0;
    }
    bool running() const {
        const std::lock_guard lock(_mutex);
        return _running;
    }
    std::vector<Notice> takeNotices() {
        const std::lock_guard lock(_mutex);
        return std::exchange(_notices, {});
    }
    bool noticesWaiting() const {
        const std::lock_guard lock(_mutex);
        return !_notices.empty();
    }
    std::pair<double, double> position() const { // ticks, seconds
        const std::lock_guard lock(_mutex);
        return {_ticks, _seconds};
    }
    uint32_t division() const {
        const std::lock_guard lock(_mutex);
        return _division;
    }
    uint32_t tempo() const {
        const std::lock_guard lock(_mutex);
        return _tempo;
    }
    void setDivision(uint32_t division) {
        const std::lock_guard lock(_mutex);
        _division = division;
    }
    void setTempo(uint32_t tempo) {
        const std::lock_guard lock(_mutex);
        _tempo = tempo;
    }

    void read(int16_t *out, int frames, int rate) override {
        const std::lock_guard lock(_mutex);
        if (!_synth || _synth->rate() != rate)
            _synth = _make(rate);
        _mix.assign(size_t(frames) * 2, 0);
        for (const StreamEvent &e : std::exchange(_messages, {}))
            apply(e);
        int at = 0;
        while (at < frames) {
            int count = frames - at;
            if (_running) {
                sendDue();
                if (!_buffers.empty()) {
                    const double seconds = (_buffers.front().events[_next].delta - _waited) * secondsPerTick();
                    count = int(std::clamp(std::ceil(seconds * rate), 1.0, double(count)));
                    _waited += count / (rate * secondsPerTick());
                    _ticks += count / (rate * secondsPerTick());
                    _seconds += double(count) / rate;
                }
            }
            _synth->render(_mix.data() + size_t(at) * 2, size_t(count));
            at += count;
        }
        for (size_t i = 0; i < _mix.size(); ++i)
            out[i] = int16_t(std::lround(std::clamp(_mix[i], -1.0f, 1.0f) * 32767));
    }

private:
    double secondsPerTick() const {
        if (_division & 0x8000) // frames a second, and ticks a frame
            return 1.0 / std::max(1, (256 - int(_division >> 8 & 0xff)) * int(_division & 0xff));
        return _tempo / 1e6 / std::max(1u, _division);
    }
    void letGo() {
        for (uint32_t channel = 0; channel < 16; ++channel) {
            _messages.push_back({0, StreamEvent::Kind::kMessage, 0x0040b0 | channel}); // the pedal up
            _messages.push_back({0, StreamEvent::Kind::kMessage, 0x007bb0 | channel}); // all notes off
        }
    }
    void apply(const StreamEvent &e) {
        if (e.kind == StreamEvent::Kind::kMessage)
            _synth->send(uint8_t(e.value), uint8_t(e.value >> 8 & 0x7f), uint8_t(e.value >> 16 & 0x7f));
        else if (e.kind == StreamEvent::Kind::kTempo)
            _tempo = std::max(1u, e.value);
        else if (e.kind == StreamEvent::Kind::kReset)
            _synth->reset();
    }
    // The events whose time has come, and the buffers they finish.
    void sendDue() {
        while (!_buffers.empty()) {
            StreamBuffer &b = _buffers.front();
            if (_next < b.events.size()) {
                const StreamEvent &e = b.events[_next];
                if (_waited + 1e-6 < e.delta)
                    return;
                _waited = std::max(0.0, _waited - e.delta);
                apply(e);
                if (e.callback)
                    _notices.push_back({kPositionMessage, b.header, e.offset});
                ++_next;
            }
            if (_next >= b.events.size()) {
                _notices.push_back({kDoneMessage, b.header, 0});
                _buffers.pop_front();
                _next = 0;
            }
        }
        _waited = 0;
    }

    mutable std::mutex _mutex;
    audio::MidiPlayer::MakeSynth _make;
    std::unique_ptr<audio::MidiSynth> _synth;
    std::vector<StreamEvent> _messages; // sent at once, before the next frame
    std::deque<StreamBuffer> _buffers;
    size_t _next = 0;    // the first buffer's next event
    double _waited = 0;  // ticks since the event before it
    double _ticks = 0;   // played
    double _seconds = 0; // played
    bool _running = false;
    uint32_t _division = 96;  // ticks a quarter note
    uint32_t _tempo = 500000; // microseconds a quarter note
    std::vector<Notice> _notices;
    std::vector<float> _mix;
};

struct MidiDevice : KernelObject {
    std::shared_ptr<SynthOutput> synth;
    audio::SoundHandle output = audio::kNoSound;
    DriverCallback callback;
    uint32_t handle = 0;
    bool stream = false;
    int queued = 0; // a stream's buffers not handed back yet
};

} // namespace

struct MidiOut::State {
    struct Notification {
        std::shared_ptr<MidiDevice> device;
        uint32_t message;
        uint32_t header;
    };

    Win32Process &process;
    audio::Mixer *mixer;
    audio::MidiPlayer::MakeSynth makeSynth;
    std::map<uint32_t, std::shared_ptr<MidiDevice>> devices;
    std::deque<Notification> notifications;
    uint32_t volume = 0xffffffff; // left in the low half
    bool workerStarted = false;

    std::shared_ptr<MidiDevice> device(uint32_t handle) const {
        const auto found = devices.find(handle);
        return found != devices.end() ? found->second : nullptr;
    }
    std::shared_ptr<MidiDevice> stream(uint32_t handle) const {
        const auto dev = device(handle);
        return dev && dev->stream ? dev : nullptr;
    }

    void applyVolume(const MidiDevice &dev) const {
        const int left = int(volume & 0xffff);
        const int right = int(volume >> 16);
        const int peak = std::max(left, right);
        mixer->setVolume(dev.output, peak * audio::kMaxVolume / 0xffff);
        mixer->setPan(dev.output, peak ? (right - left) * audio::kMaxPan / peak : 0);
    }

    bool threads() const { return process.hostThreads() && process.currentThread(); }

    uint32_t open(Cpu &c, uint32_t id, const DriverCallback &callback, bool stream) {
        if (!mixer)
            return kNoDriver;
        if (id && id != 0xffffffff)
            return kBadDevice;
        if (!c.valid(c.arg(0), 4) || !callback.valid())
            return kInvalidParameter;
        if ((stream || callback.type) && !threads())
            return kNoDriver;
        auto dev = std::make_shared<MidiDevice>();
        dev->synth = std::make_shared<SynthOutput>(makeSynth);
        dev->output = mixer->playOutput(dev->synth, audio::SoundType::kMusic);
        dev->callback = callback;
        dev->stream = stream;
        dev->handle = process.addHandle(dev);
        applyVolume(*dev);
        devices.emplace(dev->handle, dev);
        c.write32(c.arg(0), dev->handle);
        tell(c, dev, kOpenMessage, 0);
        if (stream)
            startWorker(c);
        return 0;
    }
    uint32_t close(Cpu &c, const std::shared_ptr<MidiDevice> &dev) {
        if (!dev)
            return kInvalidHandle;
        if (dev->queued)
            return kStillPlaying;
        mixer->stop(dev->output);
        devices.erase(dev->handle);
        tell(c, dev, kCloseMessage, 0);
        process.closeHandle(dev->handle);
        return 0;
    }

    void tell(Cpu &c, const std::shared_ptr<MidiDevice> &dev, uint32_t message, uint32_t header) {
        if (!dev->callback.type)
            return;
        notifications.push_back({dev, message, header});
        startWorker(c);
    }
    bool ready() const {
        return !notifications.empty() || std::any_of(devices.begin(), devices.end(), [](const auto &entry) {
            return entry.second->synth->noticesWaiting();
        });
    }
    static void markDone(Cpu &c, uint32_t header) {
        if (c.valid(header, kHeaderSize))
            c.write32(header + kHeaderFlags, (c.read32(header + kHeaderFlags) & ~kInQueue) | kDone);
    }
    void service(Cpu &c) {
        struct Told {
            std::shared_ptr<MidiDevice> device;
            SynthOutput::Notice notice;
        };
        // Taken all at once: what's told may open and close devices.
        std::vector<Told> told;
        for (const auto &[handle, dev] : devices)
            for (const SynthOutput::Notice &n : dev->synth->takeNotices()) {
                if (n.message == kDoneMessage) {
                    markDone(c, n.header);
                    --dev->queued;
                }
                told.push_back({dev, n});
            }
        pump(c);
        for (const Told &t : told) {
            if (t.notice.message == kPositionMessage && c.valid(t.notice.header + kHeaderOffset, 4))
                c.write32(t.notice.header + kHeaderOffset, t.notice.offset);
            t.device->callback.call(process, c, t.device->handle, t.notice.message, t.notice.header);
        }
        pump(c);
    }
    void pump(Cpu &c) {
        while (!notifications.empty()) {
            const Notification n = std::move(notifications.front());
            notifications.pop_front();
            n.device->callback.call(process, c, n.device->handle, n.message, n.header);
        }
    }
    void startWorker(Cpu &c) {
        if (std::exchange(workerStarted, true))
            return;
        process.createThread(
            [this, &c] {
                while (process.wait([this] { return ready(); }, 0xffffffff) && !process.ending())
                    service(c);
                return 0u;
            },
            false, "MIDI callbacks");
    }

    static bool validHeader(const Cpu &c) { return c.arg(1) && c.arg(2) >= kHeaderSize && c.valid(c.arg(1), c.arg(2)); }
    // The bytes a header holds; empty if they aren't there.
    static std::span<const uint8_t> bytesOf(Cpu &c, uint32_t header, uint32_t size) {
        const uint32_t at = c.read32(header);
        return size && at && c.valid(at, size) ? std::span<const uint8_t>(c.memory().data() + at, size)
                                               : std::span<const uint8_t>();
    }
    uint32_t streamOut(Cpu &c) const;
    uint32_t property(Cpu &c) const;
};

// midiStreamOut(stream, header, size): MIDIEVENTs, each its ticks since the
// last, a stream's number, the event, and a long one's data.
uint32_t MidiOut::State::streamOut(Cpu &c) const {
    constexpr uint32_t kTempo = 1;
    constexpr uint32_t kLongMessage = 0x80;
    const auto dev = stream(c.arg(0));
    if (!dev)
        return kInvalidHandle;
    if (!validHeader(c) || c.arg(2) < kHeaderOffset + 4)
        return kInvalidParameter;
    const uint32_t header = c.arg(1);
    const uint32_t flags = c.read32(header + kHeaderFlags);
    if (!(flags & kPrepared))
        return kUnprepared;
    if (flags & kInQueue)
        return kStillPlaying;
    const uint32_t used = c.read32(header + kHeaderUsed);
    const auto data = bytesOf(c, header, used);
    if (used > kLargestStreamBuffer || (used && data.empty()))
        return kInvalidParameter;
    StreamBuffer buffer{header, {}};
    for (size_t at = 0; at + 12 <= data.size();) {
        const uint32_t event = readLE32(data.data() + at + 8);
        StreamEvent e;
        e.delta = readLE32(data.data() + at);
        e.offset = uint32_t(at);
        e.callback = event & 0x40000000;
        at += 12;
        const uint32_t kind = event >> 24 & 0xbf;
        const uint32_t value = event & 0xffffff;
        if (kind & 0x80) {
            if (value > data.size() - at)
                return kInvalidParameter;
            if (kind == kLongMessage && isResetMessage(data.subspan(at, value)))
                e.kind = StreamEvent::Kind::kReset;
            at += (size_t(value) + 3) & ~size_t(3);
        } else if (kind == 0) {
            e.kind = StreamEvent::Kind::kMessage;
            e.value = value;
        } else if (kind == kTempo) {
            e.kind = StreamEvent::Kind::kTempo;
            e.value = value;
        }
        buffer.events.push_back(e);
    }
    c.write32(header + kHeaderFlags, (flags & ~kDone) | kInQueue | kIsStream);
    ++dev->queued;
    dev->synth->push(std::move(buffer));
    return 0;
}

// midiStreamProperty(stream, its size and value, which one and whether to set or get it)
uint32_t MidiOut::State::property(Cpu &c) const {
    constexpr uint32_t kSet = 0x80000000;
    constexpr uint32_t kGet = 0x40000000;
    constexpr uint32_t kDivision = 1;
    constexpr uint32_t kTempo = 2;
    const auto dev = stream(c.arg(0));
    if (!dev)
        return kInvalidHandle;
    const uint32_t at = c.arg(1);
    const uint32_t which = c.arg(2);
    if (!c.valid(at, 8) || c.read32(at) < 8 || !(which & (kSet | kGet)))
        return kInvalidParameter;
    const uint32_t value = c.read32(at + 4);
    switch (which & 0xffff) {
    case kDivision:
        if (which & kGet)
            c.write32(at + 4, dev->synth->division());
        else if (!value || value > 0xffff || dev->synth->running())
            return kInvalidParameter;
        else
            dev->synth->setDivision(value);
        return 0;
    case kTempo:
        if (which & kGet)
            c.write32(at + 4, dev->synth->tempo());
        else if (!value)
            return kInvalidParameter;
        else
            dev->synth->setTempo(value);
        return 0;
    default:
        return kInvalidParameter;
    }
}

MidiOut::MidiOut(Win32Process &process, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth makeSynth)
    : _state(std::make_unique<State>(process, mixer, std::move(makeSynth))) {
    State *s = _state.get();
    if (!s->makeSynth)
        s->makeSynth = [](int rate) { return std::make_unique<audio::FMSynth>(rate); };
    const auto add = [&process](const char *name, int arguments, std::function<uint32_t(Cpu &)> function) {
        process.provideStdcall("WINMM.dll", name, arguments, std::move(function));
    };
    add("midiOutGetNumDevs", 0, [s](Cpu &) { return s->mixer ? 1u : 0u; });
    // MIDIOUTCAPSA: maker, product, version, name, technology, voices,
    // notes, channels, support.
    add("midiOutGetDevCapsA", 3, [s](Cpu &c) {
        constexpr uint32_t kSize = 52;
        if (!s->mixer || (c.arg(0) && c.arg(0) != 0xffffffff && !s->device(c.arg(0))))
            return kBadDevice;
        const uint32_t out = c.arg(1);
        const uint32_t size = std::min(c.arg(2), kSize);
        if (!out || !c.valid(out, size))
            return kInvalidParameter;
        uint8_t caps[kSize]{};
        writeLE32(caps + 4, 0x100);
        const std::string name = c.arg(0) == 0xffffffff ? "MIDI Mapper" : "Reluva MIDI output";
        std::copy(name.begin(), name.end(), caps + 8);
        writeLE16(caps + 40, c.arg(0) == 0xffffffff ? 5 : 4); // MOD_MAPPER, MOD_FMSYNTH
        writeLE16(caps + 42, 128);
        writeLE16(caps + 44, 18); // the FM chip's
        writeLE16(caps + 46, 0xffff);
        writeLE32(caps + 48, 1 | 2 | 8); // a volume, left and right; streams
        std::copy_n(caps, size, c.memory().data() + out);
        return 0u;
    });
    // midiOutOpen(handle out, device, callback, instance, flags)
    add("midiOutOpen", 5,
        [s](Cpu &c) { return s->open(c, c.arg(1), {c.arg(4) & DriverCallback::kMask, c.arg(2), c.arg(3)}, false); });
    add("midiOutClose", 1, [s](Cpu &c) { return s->close(c, s->device(c.arg(0))); });
    add("midiOutShortMsg", 2, [s](Cpu &c) {
        const auto dev = s->device(c.arg(0));
        if (!dev)
            return kInvalidHandle;
        dev->synth->send(c.arg(1));
        return 0u;
    });
    add("midiOutLongMsg", 3, [s](Cpu &c) {
        const auto dev = s->device(c.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (!State::validHeader(c))
            return kInvalidParameter;
        if (!(c.read32(c.arg(1) + kHeaderFlags) & kPrepared))
            return kUnprepared;
        if (isResetMessage(State::bytesOf(c, c.arg(1), c.read32(c.arg(1) + 4))))
            dev->synth->reset();
        State::markDone(c, c.arg(1));
        s->tell(c, dev, kDoneMessage, c.arg(1));
        return 0u;
    });
    add("midiOutReset", 1, [s](Cpu &c) {
        const auto dev = s->device(c.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (dev->stream)
            dev->synth->stop();
        else
            dev->synth->silence();
        return 0u;
    });
    add("midiOutPrepareHeader", 3, [s](Cpu &c) {
        if (!s->device(c.arg(0)))
            return kInvalidHandle;
        if (!State::validHeader(c))
            return kInvalidParameter;
        const uint32_t flags = c.arg(1) + kHeaderFlags;
        c.write32(flags, c.read32(flags) | kPrepared);
        return 0u;
    });
    add("midiOutUnprepareHeader", 3, [s](Cpu &c) {
        if (!s->device(c.arg(0)))
            return kInvalidHandle;
        if (!State::validHeader(c))
            return kInvalidParameter;
        const uint32_t flags = c.arg(1) + kHeaderFlags;
        if (c.read32(flags) & kInQueue)
            return kStillPlaying;
        c.write32(flags, c.read32(flags) & ~kPrepared);
        return 0u;
    });
    add("midiOutSetVolume", 2, [s](Cpu &c) {
        if (!s->mixer || (c.arg(0) && c.arg(0) != 0xffffffff && !s->device(c.arg(0))))
            return kInvalidHandle;
        s->volume = c.arg(1);
        for (const auto &[handle, dev] : s->devices)
            s->applyVolume(*dev);
        return 0u;
    });
    add("midiOutGetVolume", 2, [s](Cpu &c) {
        if (!s->mixer || (c.arg(0) && c.arg(0) != 0xffffffff && !s->device(c.arg(0))))
            return kInvalidHandle;
        if (!c.valid(c.arg(1), 4))
            return kInvalidParameter;
        c.write32(c.arg(1), s->volume);
        return 0u;
    });
    add("midiOutGetID", 2, [s](Cpu &c) {
        if (!s->device(c.arg(0)))
            return kInvalidHandle;
        if (!c.valid(c.arg(1), 4))
            return kInvalidParameter;
        c.write32(c.arg(1), 0);
        return 0u;
    });
    // The instruments are all there; there's nothing to load ahead.
    for (const char *name : {"midiOutCachePatches", "midiOutCacheDrumPatches"})
        add(name, 4, [](Cpu &) { return kNotSupported; });
    add("midiInGetNumDevs", 0, [](Cpu &) { return 0u; });

    // midiStreamOpen(handle out, device number, how many: 1, callback, instance, flags)
    add("midiStreamOpen", 6, [s](Cpu &c) {
        if (!c.valid(c.arg(1), 4) || c.arg(2) != 1)
            return kInvalidParameter;
        return s->open(c, c.read32(c.arg(1)), {c.arg(5) & DriverCallback::kMask, c.arg(3), c.arg(4)}, true);
    });
    add("midiStreamClose", 1, [s](Cpu &c) {
        const auto dev = s->stream(c.arg(0));
        if (dev) {
            dev->synth->stop();
            s->service(c);
        }
        return s->close(c, dev);
    });
    add("midiStreamOut", 3, [s](Cpu &c) { return s->streamOut(c); });
    add("midiStreamProperty", 3, [s](Cpu &c) { return s->property(c); });
    const auto transport = [s, add](const char *name, void (*act)(SynthOutput &)) {
        add(name, 1, [s, act](Cpu &c) {
            const auto dev = s->stream(c.arg(0));
            if (!dev)
                return kInvalidHandle;
            act(*dev->synth);
            return 0u;
        });
    };
    transport("midiStreamRestart", [](SynthOutput &o) { o.setRunning(true); });
    transport("midiStreamPause", [](SynthOutput &o) { o.setRunning(false); });
    transport("midiStreamStop", [](SynthOutput &o) { o.stop(); });
    // midiStreamPosition(stream, MMTIME, size): in ms if it asks for them, else in ticks.
    add("midiStreamPosition", 3, [s](Cpu &c) {
        const auto dev = s->stream(c.arg(0));
        if (!dev)
            return kInvalidHandle;
        if (c.arg(2) < 8 || !c.valid(c.arg(1), 8))
            return kInvalidParameter;
        const auto [ticks, seconds] = dev->synth->position();
        const bool ms = c.read32(c.arg(1)) == kTimeMs;
        c.write32(c.arg(1), ms ? kTimeMs : kTimeTicks);
        c.write32(c.arg(1) + 4, uint32_t(uint64_t(ms ? seconds * 1000 : ticks)));
        return 0u;
    });
}

MidiOut::~MidiOut() {
    for (const auto &[handle, dev] : _state->devices)
        _state->mixer->stop(dev->output);
}

} // namespace reluva::x86
