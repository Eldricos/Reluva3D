// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi.h"

#include "audio/midi_port.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>

namespace reluva::audio {

namespace {

constexpr size_t kMostVoices = 64;

constexpr uint32_t kDefaultTempo = 500000; // microseconds a quarter note: 120 beats a minute

uint32_t big(const uint8_t *p, int bytes) {
    uint32_t v = 0;
    for (int i = 0; i < bytes; ++i)
        v = v << 8 | p[i];
    return v;
}

// A track's bytes, read in order; past the end, zeros and `ok` false.
struct Track {
    const uint8_t *at;
    const uint8_t *end;
    bool ok = true;

    uint8_t byte() {
        if (at < end)
            return *at++;
        ok = false;
        return 0;
    }
    // MIDI files' variable-length numbers: 7 bits a byte, 4 bytes at most.
    uint32_t number() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const uint8_t b = byte();
            v = v << 7 | (b & 0x7f);
            if (!(b & 0x80))
                break;
        }
        return v;
    }
    std::vector<uint8_t> bytes(uint32_t count) {
        if (count > size_t(end - at)) {
            ok = false;
            return {};
        }
        std::vector<uint8_t> out(at, at + count);
        at += count;
        return out;
    }
};

// One track's events, from `tick` on; where it ends.
uint32_t readTrack(Track t, uint32_t tick, std::vector<MidiSequence::Event> &out) {
    uint8_t running = 0;
    while (t.ok && t.at < t.end) {
        tick += t.number();
        uint8_t status = t.byte();
        uint8_t first = 0;
        const bool runs = t.ok && status < 0x80;
        if (runs) {
            if (!running)
                break;
            first = std::exchange(status, running);
        }
        MidiSequence::Event e;
        e.tick = tick;
        if (status == 0xff) {
            const uint8_t type = t.byte();
            const std::vector<uint8_t> data = t.bytes(t.number());
            if (!t.ok || type == 0x2f) // the track's end
                break;
            if (type != 0x51 || data.size() != 3)
                continue;
            e.tempo = big(data.data(), 3);
        } else if (status == 0xf0 || status == 0xf7) {
            running = 0;
            e.exclusive = t.bytes(t.number());
            if (status == 0xf7) // bytes sent as they are: a long message's later parts, mostly
                continue;
            e.exclusive.insert(e.exclusive.begin(), 0xf0);
        } else if (status < 0xf0) {
            running = status;
            const uint8_t a = runs ? first : t.byte();
            const uint8_t b = (status & 0xe0) == 0xc0 ? 0 : t.byte(); // programs and pressure have one
            e.message = uint32_t(status) | uint32_t(a & 0x7f) << 8 | uint32_t(b & 0x7f) << 16;
        } else {
            break; // no other message may be in a file
        }
        if (t.ok)
            out.push_back(std::move(e));
    }
    return tick;
}

} // namespace

void GeneralMidiSynth::selectBank(Channel &c, bool coarse, uint32_t value) {
    c.bank = coarse ? (c.bank & 0x7f) | value << 8 : (c.bank & 0x7f00) | value;
}

GeneralMidiSynth::GeneralMidiSynth(std::shared_ptr<const MidiInstruments> instruments, Clock clock)
    : _instruments(std::move(instruments)), _port(_instruments->port()), _clock(std::move(clock)) {
}

GeneralMidiSynth::~GeneralMidiSynth() {
    silencePort();
}

// A device keeps playing what it was told until it's told otherwise:
// every channel's sound off, its controllers reset and its notes off.
void GeneralMidiSynth::silencePort() {
    if (!_port)
        return;
    for (uint32_t channel = 0; channel < 16; ++channel) {
        _port->send(0x78b0 | channel);
        _port->send(0x79b0 | channel);
        _port->send(0x7bb0 | channel);
    }
}

void GeneralMidiSynth::add(Event event) {
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_events.empty())
        event.ms = std::max(event.ms, _events.back().ms);
    _events.push_back(std::move(event));
}

void GeneralMidiSynth::send(uint32_t message, double ms) {
    // The rhythm part (channel 10) has no programs to map.
    if (const auto *map = _instruments->programMap(); map && (message & 0xf0) == 0xc0 && (message & 15) != 9)
        message = (message & ~0xff00u) | uint32_t((*map)[message >> 8 & 0x7f]) << 8;
    // The instruments a note will need are made here, not as it's played.
    const int channel = int(message & 15);
    const uint32_t data = message >> 8 & 0x7f;
    const uint32_t value = message >> 16 & 0x7f;
    Channel ahead;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        Channel &c = _sent[size_t(channel)];
        if ((message & 0xf0) == 0xb0 && (data == 0 || data == 32))
            selectBank(c, data == 0, value);
        if ((message & 0xf0) == 0xc0) {
            c.playBank = c.bank;
            c.program = data;
        }
        ahead = c;
    }
    if (((message & 0xf0) == 0xc0 || (message & 0xf0) == 0x90) && !_instruments->frequencyModulation())
        patchOf(channel, ahead);
    if ((message & 0xff) >= 0x80 && (message & 0xff) < 0xf0)
        add({ms, message, {}});
}

void GeneralMidiSynth::sendExclusive(std::vector<uint8_t> message, double ms) {
    add({ms, 0, std::move(message)});
}

void GeneralMidiSynth::reset() {
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _events.clear();
        _sent = {};
        _master = 1;
        start();
    }
    silencePort();
}

void GeneralMidiSynth::clear(double ms) {
    std::lock_guard<std::mutex> lock(_mutex);
    std::erase_if(_events, [](const Event &e) { return (e.message & 0xe0) == 0x80; });
    for (Event &e : _events)
        e.ms = std::min(e.ms, ms);
    for (uint32_t channel = 0; channel < _channels.size(); ++channel) {
        _events.push_back({ms, 0x40b0 | channel, {}}); // the pedal up
        _events.push_back({ms, 0x7bb0 | channel, {}});
    }
}

void GeneralMidiSynth::start() {
    _channels = {};
    if (_fm)
        _fm->reset();
    if (!_synth)
        return;
    _synth = std::make_unique<DlsSynth>(_synth->rate());
    _synth->setVoiceLimit(kMostVoices);
}

void GeneralMidiSynth::setVolume(double left, double right) {
    std::lock_guard<std::mutex> lock(_mutex);
    _left = left;
    _right = right;
}

size_t GeneralMidiSynth::voices() const {
    std::lock_guard<std::mutex> lock(_mutex);
    if (_fm)
        return size_t(_fm->voices());
    return _synth ? _synth->voices() : 0;
}

MidiInstruments::Patch GeneralMidiSynth::patchOf(int channel, const Channel &c) const {
    return _instruments->patch(c.playBank | (channel == 9 ? DlsInstrument::kDrums : 0), c.program);
}

void GeneralMidiSynth::setPitch(int channel) {
    const Channel &c = _channels[size_t(channel)];
    _synth->setPitchBend(channel, float(c.bend / 8192.0 * c.bendRange + c.coarse + c.fine));
}

// "Reset All Controllers", as MIDI's Recommended Practice 15 has it: the
// volume, the pan and the program stay.
void GeneralMidiSynth::resetControllers(int channel) {
    Channel &c = _channels[size_t(channel)];
    c.bend = 0;
    c.parameter = 0x3fff;
    setPitch(channel);
    _synth->setExpression(channel, 127);
    _synth->setModWheel(channel, 0);
    _synth->setSustain(channel, false);
}

void GeneralMidiSynth::control(int channel, int controller, int value) {
    Channel &c = _channels[size_t(channel)];
    switch (controller) {
    case 0:
    case 32:
        selectBank(c, controller == 0, uint32_t(value));
        break;
    case 1:
        _synth->setModWheel(channel, value);
        break;
    case 7:
        _synth->setVolume(channel, value);
        break;
    case 10:
        _synth->setPan(channel, value);
        break;
    case 11:
        _synth->setExpression(channel, value);
        break;
    case 64:
        _synth->setSustain(channel, value >= 64);
        break;
    case 98: // a parameter that isn't registered: none is known here
    case 99:
        c.parameter = 0x3fff;
        break;
    case 100:
        c.parameter = (c.parameter & 0x3f80) | value;
        break;
    case 101:
        c.parameter = (c.parameter & 0x7f) | value << 7;
        break;
    case 6: // data entry, coarse, and fine below
        if (c.parameter < int(c.data.size()))
            c.data[size_t(c.parameter)] = value;
        [[fallthrough]];
    case 38: {
        const int fine = controller == 38 ? value : 0;
        if (c.parameter == 0) // the bend's range: semitones and cents
            c.bendRange = c.data[0] + fine / 100.0;
        else if (c.parameter == 1) // fine tuning: a semitone either way
            c.fine = ((c.data[1] << 7 | fine) - 8192) / 8192.0;
        else if (c.parameter == 2) // coarse tuning
            c.coarse = c.data[2] - 64;
        setPitch(channel);
        break;
    }
    case 120:
        _synth->cutNotes(channel);
        break;
    case 121:
        resetControllers(channel);
        break;
    default:
        if (controller >= 123) // All Notes Off, and the modes that do it too
            _synth->releaseAll(channel);
        break;
    }
}

void GeneralMidiSynth::play(const Event &event) {
    if (_port) {
        if (!event.exclusive.empty()) {
            // A program's buffer may go on past its message's end; what
            // follows would reach the device as stray bytes.
            const auto end = std::find(event.exclusive.begin(), event.exclusive.end(), uint8_t(0xf7));
            _port->sendExclusive(end == event.exclusive.end() ? event.exclusive
                                                              : std::vector<uint8_t>(event.exclusive.begin(), end + 1));
        } else
            _port->send(event.message);
        return;
    }
    if (!event.exclusive.empty()) {
        // Universal messages, to every device (0x7f) or one: GM System On
        // and Master Volume.
        const std::vector<uint8_t> &x = event.exclusive;
        if (x.size() >= 6 && x[1] == 0x7e && x[3] == 9 && x[4] == 1)
            start();
        else if (x.size() >= 8 && x[1] == 0x7f && x[3] == 4 && x[4] == 1)
            _master = ((x[6] & 0x7f) << 7 | (x[5] & 0x7f)) / 16383.0;
        return;
    }
    const int channel = int(event.message & 15);
    const int a = int(event.message >> 8 & 0x7f);
    const int b = int(event.message >> 16 & 0x7f);
    if (_fm) {
        // The FM synthesizer keeps its own channels: programs, controllers
        // and the bend's range.
        _fm->send(uint8_t(event.message), uint8_t(a), uint8_t(b));
        return;
    }
    Channel &c = _channels[size_t(channel)];
    switch (event.message & 0xf0) {
    case 0x80:
        _synth->noteOff(channel, a);
        break;
    case 0x90:
        if (!b) {
            _synth->noteOff(channel, a);
            break;
        }
        if (!std::exchange(c.chosen, true)) {
            const MidiInstruments::Patch patch = patchOf(channel, c);
            _synth->setInstrument(channel, patch.collection, patch.instrument);
        }
        _synth->noteOn(channel, a, b);
        break;
    case 0xb0:
        control(channel, a, b);
        break;
    case 0xc0:
        c.playBank = c.bank;
        c.program = uint32_t(a);
        c.chosen = false;
        break;
    case 0xe0:
        c.bend = (b << 7 | a) - 8192;
        setPitch(channel);
        break;
    default:
        break;
    }
}

void GeneralMidiSynth::read(int16_t *out, int frames, int rate) {
    std::lock_guard<std::mutex> lock(_mutex);
    std::fill_n(out, size_t(frames) * 2, int16_t(0));
    if (frames <= 0 || rate <= 0)
        return;
    if (_port) {
        // Nothing made here: the messages go out as they're due.
    } else if (_instruments->frequencyModulation()) {
        if (!_fm || _fm->rate() != rate) {
            _fm = std::make_unique<FMSynth>(rate);
            start();
        }
    } else if (!_synth || _synth->rate() != rate) {
        _synth = std::make_unique<DlsSynth>(rate);
        start();
    }
    const double perMs = rate / 1000.0;
    const double span = frames / perMs;
    // What's read now is heard after what was read before it, so messages
    // are played a read late, each as far into it as it was into the clock.
    if (_clock) {
        constexpr double kDrift = 40; // ms the clock may be out before it's followed again
        const double due = _clock() - span;
        if (!std::exchange(_following, true) || std::abs(due - _at) > kDrift)
            _at = due;
    }
    if (_port) {
        while (!_events.empty() && (!_clock || _events.front().ms <= _at + span + 0.001)) {
            play(_events.front());
            _events.pop_front();
        }
        _at += span;
        return;
    }
    _mix.assign(size_t(frames) * 2, 0);
    int done = 0;
    while (done < frames) {
        while (!_events.empty() && (!_clock || _events.front().ms <= _at + done / perMs + 0.001)) {
            play(_events.front());
            _events.pop_front();
        }
        int next = frames;
        if (!_events.empty())
            next = std::min(
                frames,
                std::max(done + 1, int(std::ceil(std::min((_events.front().ms - _at) * perMs, double(frames))))));
        if (_fm)
            _fm->render(_mix.data() + size_t(done) * 2, size_t(next - done));
        else
            _synth->render(_mix.data() + size_t(done) * 2, size_t(next - done));
        done = next;
    }
    _at += span;
    for (int i = 0; i < frames; ++i) {
        const double side[2] = {_left * _master, _right * _master};
        for (int s = 0; s < 2; ++s) {
            const double v = double(_mix[size_t(2 * i + s)]) * side[s];
            out[2 * i + s] = int16_t(std::lround(std::clamp(v, -1.0, 1.0) * 32767));
        }
    }
}

double MidiSequence::msAt(double tick) const {
    if (!ticksPerQuarter)
        return tick * msPerTick;
    double ms = 0;
    double from = 0;
    uint32_t tempo = kDefaultTempo;
    for (const Event &e : events) {
        if (e.tick > tick)
            break;
        if (!e.tempo)
            continue;
        ms += (e.tick - from) * tempo / 1000.0 / ticksPerQuarter;
        from = e.tick;
        tempo = e.tempo;
    }
    return ms + (tick - from) * tempo / 1000.0 / ticksPerQuarter;
}

double MidiSequence::tickAt(double ms) const {
    if (!ticksPerQuarter)
        return msPerTick > 0 ? ms / msPerTick : 0;
    double from = 0;
    double start = 0;
    uint32_t tempo = kDefaultTempo;
    for (const Event &e : events) {
        if (e.ms > ms)
            break;
        if (!e.tempo)
            continue;
        from = e.tick;
        start = e.ms;
        tempo = e.tempo;
    }
    return from + (ms - start) * 1000.0 * ticksPerQuarter / tempo;
}

Error readMidiFile(const std::vector<uint8_t> &data, MidiSequence &out) {
    out = {};
    const uint8_t *p = data.data();
    size_t size = data.size();
    // A RIFF RMID file: the MIDI file is its "data" chunk.
    if (size >= 12 && !std::memcmp(p, "RIFF", 4) && !std::memcmp(p + 8, "RMID", 4)) {
        size_t at = 12;
        while (at + 8 <= size && std::memcmp(p + at, "data", 4) != 0) {
            const size_t length = p[at + 4] | p[at + 5] << 8 | p[at + 6] << 16 | size_t(p[at + 7]) << 24;
            at += 8 + length + (length & 1);
        }
        if (at + 8 > size)
            return Error::fail("RMID file without MIDI data");
        p += at + 8;
        size -= at + 8;
    }
    if (size < 14 || std::memcmp(p, "MThd", 4) != 0 || big(p + 4, 4) < 6)
        return Error::fail("not a MIDI file");
    const uint32_t format = big(p + 8, 2);
    const uint32_t division = big(p + 12, 2);
    if (division & 0x8000) {
        const int framesPerSecond = 256 - int(division >> 8); // kept as a negative number
        const uint32_t ticksPerFrame = division & 0xff;
        if (!ticksPerFrame)
            return Error::fail("MIDI file without a time division");
        // 29 stands for 30 dropping frames, 29.97 a second.
        out.msPerTick = 1000 / ((framesPerSecond == 29 ? 29.97 : framesPerSecond) * ticksPerFrame);
    } else {
        out.ticksPerQuarter = int(division);
        if (!division)
            return Error::fail("MIDI file without a time division");
    }
    bool any = false;
    for (size_t at = 8 + size_t(big(p + 4, 4)); at + 8 <= size;) {
        const size_t length = std::min(size_t(big(p + at + 4, 4)), size - at - 8);
        if (!std::memcmp(p + at, "MTrk", 4)) {
            any = true;
            const uint8_t *track = p + at + 8;
            const uint32_t end = readTrack({track, track + length}, format == 2 ? out.lengthTicks : 0, out.events);
            out.lengthTicks = std::max(out.lengthTicks, end);
        }
        at += 8 + length;
    }
    if (!any)
        return Error::fail("MIDI file without tracks");
    std::stable_sort(out.events.begin(), out.events.end(),
                     [](const MidiSequence::Event &a, const MidiSequence::Event &b) { return a.tick < b.tick; });
    double ms = 0;
    uint32_t tick = 0;
    uint32_t tempo = kDefaultTempo;
    const auto perTick = [&] { return out.ticksPerQuarter ? tempo / 1000.0 / out.ticksPerQuarter : out.msPerTick; };
    for (MidiSequence::Event &e : out.events) {
        ms += (e.tick - tick) * perTick();
        tick = e.tick;
        e.ms = ms;
        if (e.tempo)
            tempo = e.tempo;
    }
    out.lengthMs = ms + (out.lengthTicks - tick) * perTick();
    return Error::success();
}

bool hasTwoParts(const MidiSequence &sequence) {
    uint32_t sounding = 0; // a bit for each channel with notes
    for (const MidiSequence::Event &e : sequence.events)
        if ((e.message & 0xf0) == 0x90 && e.message >> 16 & 0x7f)
            sounding |= 1u << (e.message & 15);
    return sounding & 0x3ff && !(sounding & 0xc00) && sounding & 0xf000;
}

void keepExtendedPart(MidiSequence &sequence) {
    std::erase_if(sequence.events, [](const MidiSequence::Event &e) {
        const uint32_t status = e.message & 0xff;
        return status >= 0x80 && status < 0xf0 && (status & 15) > 9;
    });
}

MidiSong::MidiSong(std::shared_ptr<const MidiSequence> sequence, std::shared_ptr<const MidiInstruments> instruments,
                   double fromMs, double toMs, double speed)
    : _sequence(std::move(sequence)), _ms(fromMs), _synth(std::move(instruments), [this] { return _ms; }) {
    // The times to play at: the speed is had by bringing them nearer.
    const auto played = [&](double ms) { return fromMs + (std::max(ms, 0.0) - fromMs) / speed; };
    for (const MidiSequence::Event &e : _sequence->events) {
        if (e.ms >= toMs)
            break;
        const uint32_t kind = e.message & 0xf0;
        if (e.ms < fromMs && (kind == 0x80 || kind == 0x90))
            continue;
        if (!e.exclusive.empty())
            _synth.sendExclusive(e.exclusive, played(e.ms));
        else if (e.message)
            _synth.send(e.message, played(e.ms));
    }
    for (uint32_t channel = 0; channel < 16; ++channel)
        _synth.send(0x7bb0 | channel, played(toMs)); // All Notes Off
}

void MidiSong::read(int16_t *out, int frames, int rate) {
    // The synthesizer plays the read that ends at its clock.
    _ms += frames * 1000.0 / std::max(rate, 1);
    _synth.read(out, frames, rate);
}

} // namespace reluva::audio
