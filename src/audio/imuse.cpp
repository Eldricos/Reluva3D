// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/imuse.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace reluva::audio {

namespace {

constexpr int kNoteOff = 0x80;
constexpr int kNoteOn = 0x90;
constexpr int kControl = 0xb0;
constexpr int kProgram = 0xc0;
constexpr int kBend = 0xe0;

// Controllers, by MIDI's numbers but for 16 to 18, which are iMUSE's own.
constexpr int kBankHigh = 0;
constexpr int kModulation = 1;
constexpr int kDataHigh = 6;
constexpr int kVolume = 7;
constexpr int kPan = 10;
constexpr int kBendRange = 16;
constexpr int kReserve = 17;
constexpr int kPriority = 18;
constexpr int kPedal = 64;
constexpr int kParameterLow = 100;
constexpr int kParameterHigh = 101;
constexpr int kAllNotesOff = 123;

constexpr int kDeviceBendRange = 16; // semitones, the synthesizer's
constexpr int kMaxBendRange = 12;

// iMUSE's own messages are system exclusive ones with the number kept for
// research, and then a type.
constexpr uint8_t kImuse = 0x7d;
constexpr uint8_t kJump = 1;
constexpr size_t kJumpSize = 10;
constexpr int kNeverJump = 0x80;
// Jumps that lead to each other with no time between them would never end.
constexpr int kMaxJumps = 16;

constexpr int kMaxMeasure = 1000;
constexpr int kMaxBeat = 12;
constexpr int kMaxTick = 480;
constexpr size_t kMaxNotes = 12; // at once
constexpr double kGap = 10;      // ticks between a lasting note and the same one struck

constexpr double kStep = 1.0 / ImuseFade::kRate;
constexpr int kStepsHeard = 6;

// As the original's General MIDI driver makes soft notes louder.
int velocityOf(int velocity) {
    return (velocity * 110 >> 7) + 17;
}

} // namespace

void ImuseFade::start(int to, int steps) {
    _from = _value;
    _to = to;
    _steps = _left = std::max(steps, 0);
    if (!_left)
        _value = to;
}

bool ImuseFade::step() {
    if (!_left || --_left % kStepsHeard)
        return false;
    const int before = _value;
    _value = _from + (_to - _from) * (_steps - _left) / _steps;
    return _value != before;
}

// What a tempo or a time signature changes, for a file with so many ticks to a quarter note.
void ImuseSequencer::Scan::pass(const MidiTrack::Event &event, int quarter) {
    if (const uint32_t to = event.tempo())
        tempo = to;
    if (event.status != MidiTrack::kMeta || event.data1 != MidiTrack::kTimeSignature || event.body.size() < 2)
        return;
    enter(event.tick);
    const int ticks = event.body[1] < 16 ? quarter * 4 >> event.body[1] : 0; // the beat's length is a power of 2
    if (event.body[0] && ticks) {
        beats = event.body[0];
        beatTicks = ticks;
    }
}

// Counts the measures up to a tick.
void ImuseSequencer::Scan::enter(uint32_t tick) {
    const auto length = uint32_t(beats * beatTicks);
    const uint32_t passed = (tick - measureTick) / length;
    measure += int(passed);
    measureTick += passed * length;
}

void ImuseSequencer::start(std::shared_ptr<const MidiTracks> music) {
    stop();
    if (!music || music->tracks.empty() || music->division >= 0x8000)
        return;
    _music = std::move(music);
    _track = 0;
    _scan = {};
    _scan.beatTicks = _music->division;
    _tick = 0;
    _hook = 0;
    _fade = ImuseFade(kImuseMaxVolume);
}

void ImuseSequencer::stop() {
    endNotes();
    _parts.fill({});
    _music = nullptr;
    _drums = nullptr;
}

ImuseSequencer::Place ImuseSequencer::place() const {
    if (!_music)
        return {};
    Scan now = _scan;
    now.enter(uint32_t(_tick));
    const int tick = int(uint32_t(_tick) - now.measureTick);
    return {int(_track) + 1, now.measure, tick / now.beatTicks + 1, tick % now.beatTicks};
}

bool ImuseSequencer::jump(const Place &to, bool sustain) {
    if (!_music || to.track < 1 || size_t(to.track) > _music->tracks.size() || to.measure < 1 ||
        to.measure > kMaxMeasure || to.beat < 1 || to.beat > kMaxBeat || to.tick < 0 || to.tick >= kMaxTick)
        return false;
    const Place now = place();
    const bool ahead =
        to.track == now.track && std::tie(to.measure, to.beat, to.tick) >= std::tie(now.measure, now.beat, now.tick);
    Scan scan = _scan;
    if (!ahead) {
        scan.next = 0;
        scan.measureTick = 0;
        scan.measure = 1;
    }
    const MidiTrack &there = _music->tracks[size_t(to.track) - 1];
    int64_t target = 0;
    for (;; ++scan.next) {
        target = scan.measureTick + (int64_t(to.measure - scan.measure) * scan.beats + to.beat - 1) * scan.beatTicks +
                 to.tick;
        if (scan.next == there.events.size() || there.events[scan.next].tick >= target)
            break;
        scan.pass(there.events[scan.next], _music->division);
    }
    if (target > there.ticks)
        return false;

    std::vector<Lasting> notes;
    if (sustain)
        notes = lasting();
    else
        endNotes();
    _track = size_t(to.track) - 1;
    _scan = scan;
    _tick = double(target);
    if (sustain) {
        endBefore(notes);
        _lasting = std::move(notes);
    }
    for (Part &part : _parts) {
        part.notes.reset();
        part.held.reset();
        part.pedal = false;
        part.modulation = 0;
        part.bend = 0;
        sendControl(part, kModulation, 0);
        sendBend(part);
    }
    return true;
}

// The notes that sound, each with the time to its end in the track. One with none ends at once.
std::vector<ImuseSequencer::Lasting> ImuseSequencer::lasting() const {
    std::vector<Lasting> out = _lasting;
    std::array<std::bitset<128>, 16> open;
    size_t count = 0;
    for (size_t p = 0; p < _parts.size(); ++p) {
        const Part &part = _parts[p];
        open[p] = part.notes & ~part.held;
        count += open[p].count();
        for (int key = 0; key < 128; ++key)
            if (part.held[size_t(key)])
                out.push_back({part.channel, key, 0});
    }
    const auto end = [&](size_t part, int key, double left) {
        out.push_back({_parts[part].channel, key, left});
        open[part].reset(size_t(key));
        --count;
    };
    const auto &events = track().events;
    for (size_t i = _scan.next; count && i < events.size(); ++i) {
        const MidiTrack::Event &e = events[i];
        const int kind = e.status & 0xf0;
        const auto part = size_t(e.status & 15);
        if ((kind == kNoteOff || (kind == kNoteOn && !e.data2)) && open[part][e.data1])
            end(part, e.data1, e.tick - _tick);
    }
    for (size_t p = 0; p < open.size(); ++p)
        for (int key = 0; key < 128; ++key)
            if (open[p][size_t(key)])
                end(p, key, 0);
    return out;
}

// Ends notes a little before the track strikes them again.
void ImuseSequencer::endBefore(std::vector<Lasting> &notes) const {
    double longest = 0;
    for (const Lasting &note : notes)
        longest = std::max(longest, note.left);
    const auto &events = track().events;
    for (size_t i = _scan.next; i < events.size() && events[i].tick - _tick <= longest; ++i) {
        const MidiTrack::Event &e = events[i];
        if ((e.status & 0xf0) != kNoteOn || !e.data2)
            continue;
        const int channel = _parts[size_t(e.status & 15)].channel;
        for (Lasting &note : notes)
            if (note.channel == channel && note.key == e.data1)
                note.left = std::clamp(e.tick - _tick - kGap, 0.0, note.left);
    }
}

void ImuseSequencer::fade(int volume, int steps) {
    _fade.start(volume, steps);
    if (_fade.running())
        return;
    if (volume)
        sendVolumes();
    else
        stop();
}

void ImuseSequencer::setVolume(int volume) {
    if (std::exchange(_volume, volume) != volume)
        sendVolumes();
}

void ImuseSequencer::setSpeed(double speed) {
    if (speed > 0)
        _speed = speed;
}

double ImuseSequencer::nextEvent() const {
    const auto &events = track().events;
    return _scan.next < events.size() ? events[_scan.next].tick : track().ticks;
}

double ImuseSequencer::ticksToNext() const {
    double ticks = std::max(0.0, nextEvent() - _tick);
    for (const Lasting &note : _lasting)
        ticks = std::min(ticks, note.left);
    return ticks;
}

void ImuseSequencer::advance(double seconds) {
    double left = seconds * _speed;
    playDue();
    while (left > 0) {
        double pass = std::min(left, kStep - _clock);
        if (_music) {
            double ticks = ticksToNext();
            const double due = ticks * secondsPerTick();
            const bool arrives = due <= pass;
            if (arrives)
                pass = due;
            else
                ticks = pass / secondsPerTick();
            // Set rather than added to, as is the clock: a sum may come out just short.
            const double event = nextEvent();
            _tick = arrives && ticks >= event - _tick ? event : _tick + ticks;
            for (Lasting &note : _lasting)
                note.left = std::max(0.0, note.left - ticks);
        }
        left -= pass;
        if (pass > 0)
            _jumps = 0;
        const bool steps = pass >= kStep - _clock;
        _clock = steps ? 0 : _clock + pass;
        if (steps)
            step();
        playDue();
    }
}

double ImuseSequencer::untilNext() const {
    double next = kStep - _clock;
    if (_music)
        next = std::min(next, ticksToNext() * secondsPerTick());
    return next / _speed;
}

void ImuseSequencer::playDue() {
    std::erase_if(_lasting, [this](const Lasting &note) {
        if (note.left > 0)
            return false;
        endNote(note.channel, note.key);
        return true;
    });
    while (_music) {
        const auto &events = track().events;
        if (_scan.next == events.size()) {
            if (track().ticks <= _tick)
                stop();
            return;
        }
        const MidiTrack::Event &e = events[_scan.next];
        if (e.tick > _tick)
            return;
        ++_scan.next;
        play(e);
    }
}

void ImuseSequencer::play(const MidiTrack::Event &e) {
    if (e.status == MidiTrack::kMeta) {
        _scan.pass(e, _music->division);
        return;
    }
    if (e.status == MidiTrack::kSystemExclusive) {
        exclusive(e.body);
        return;
    }
    Part &part = _parts[size_t(e.status & 15)];
    switch (e.status & 0xf0) {
    case kNoteOff:
        letGo(part, e.data1);
        break;
    case kNoteOn:
        if (e.data2)
            strike(part, e.data1, e.data2);
        else
            letGo(part, e.data1);
        break;
    case kControl:
        control(part, e.data1, e.data2);
        break;
    case kProgram:
        takeProgram(part, e.data1);
        break;
    case kBend:
        part.bend = (e.data1 | e.data2 << 7) - 0x2000;
        sendBend(part);
        break;
    default: // pressure, which iMUSE leaves out too
        break;
    }
}

void ImuseSequencer::exclusive(const std::vector<uint8_t> &m) {
    if (m.size() < kJumpSize || m[0] != kImuse || m[1] != kJump)
        return;
    // The hook lets one numbered jump be taken, or one of the others not be.
    const int id = m[2];
    const bool named = _hook == (id ? id : kNeverJump);
    if (named)
        _hook = 0;
    if (named == (id != 0) && ++_jumps <= kMaxJumps)
        jump({m[3], m[4] << 7 | m[5], m[6], m[7] << 7 | m[8]}, m[9] != 0);
}

void ImuseSequencer::control(Part &part, int number, int value) {
    switch (number) {
    case kModulation:
        part.modulation = value;
        sendControl(part, number, value);
        break;
    case kVolume:
        part.volume = value;
        sendVolume(part);
        break;
    case kPan:
        part.pan = value;
        sendControl(part, number, value);
        break;
    case kBendRange:
        part.bendRange = std::min(value, kMaxBendRange);
        sendBend(part);
        break;
    case kReserve:
        part.reserve = value;
        if (part.channel != kDrumChannel)
            rank(part);
        break;
    case kPriority:
        part.priority = value;
        if (part.channel != kDrumChannel)
            rank(part);
        break;
    case kPedal:
        part.pedal = value >= 64;
        for (int key = 0; !part.pedal && key < 128; ++key)
            if (part.held[size_t(key)])
                letGo(part, key);
        break;
    case kAllNotesOff:
        part.pedal = false;
        silence(part);
        break;
    default:
        break;
    }
}

void ImuseSequencer::takeProgram(Part &part, int program) {
    part.program = program;
    if (part.channel != kDrumChannel && part.channel != kNoChannel) {
        send(kProgram, part.channel, program, 0);
        return;
    }
    silence(part);
    if (_drums == &part)
        _drums = nullptr;
    std::bitset<16> taken;
    taken.set(size_t(kDrumChannel));
    for (const Part &other : _parts)
        if (other.channel != kNoChannel)
            taken.set(size_t(other.channel));
    for (part.channel = 0; part.channel < 16 && taken[size_t(part.channel)];)
        ++part.channel;
    if (part.channel == 16)
        part.channel = kNoChannel;
    sendSettings(part);
}

void ImuseSequencer::strike(Part &part, int key, int velocity) {
    if (part.channel == kNoChannel || !volumeOf(part))
        return;
    if (part.notes[size_t(key)])
        endNote(part.channel, key);
    if (part.channel == kDrumChannel && _drums != &part) {
        _drums = &part;
        sendVolume(part);
    }
    part.notes.set(size_t(key));
    part.held.reset(size_t(key));
    rank(part);
    startNote(part.channel, key, velocityOf(velocity));
}

void ImuseSequencer::letGo(Part &part, int key) {
    if (!part.notes[size_t(key)])
        return;
    part.held.set(size_t(key), part.pedal);
    if (part.pedal)
        return;
    part.notes.reset(size_t(key));
    endNote(part.channel, key);
}

// Tells its channel how its notes stand to others'. The drums' channel is
// told by each part as it strikes one.
void ImuseSequencer::rank(const Part &part) {
    if (part.channel == kNoChannel)
        return;
    _channels[size_t(part.channel)].reserve = part.reserve;
    _channels[size_t(part.channel)].priority = part.priority;
}

// A note for which there's no more room takes the place of one that matters
// less, or as little, or isn't played (0x1018b in GMIDI.MDR).
void ImuseSequencer::startNote(int channel, int key, int velocity) {
    Channel &its = _channels[size_t(channel)];
    if (_sounding.size() == kMaxNotes) {
        auto least = _sounding.end();
        const Channel *lowest = &its;
        for (auto note = _sounding.end(); note-- != _sounding.begin();) {
            const Channel &other = _channels[size_t(note->channel)];
            if (other.crowded == lowest->crowded ? other.priority > lowest->priority : !other.crowded)
                continue;
            least = note;
            lowest = &other;
        }
        if (least == _sounding.end())
            return;
        drop(least);
    }
    _sounding.push_back({channel, key});
    its.crowded = ++its.notes > its.reserve;
    send(kNoteOn, channel, key, velocity);
}

// Ends a note, if it hasn't had to give way.
void ImuseSequencer::endNote(int channel, int key) {
    const auto found = std::find_if(_sounding.rbegin(), _sounding.rend(),
                                    [&](const Note &note) { return note.channel == channel && note.key == key; });
    if (found != _sounding.rend())
        drop(std::prev(found.base()));
}

void ImuseSequencer::drop(std::vector<Note>::iterator note) {
    send(kNoteOff, note->channel, note->key, 0);
    Channel &its = _channels[size_t(note->channel)];
    its.crowded = --its.notes > its.reserve;
    _sounding.erase(note);
}

void ImuseSequencer::silence(Part &part) {
    for (int key = 0; key < 128; ++key)
        if (part.notes[size_t(key)])
            endNote(part.channel, key);
    part.notes.reset();
    part.held.reset();
}

void ImuseSequencer::endNotes() {
    for (Part &part : _parts)
        silence(part);
    for (const Lasting &note : _lasting)
        endNote(note.channel, note.key);
    _lasting.clear();
}

int ImuseSequencer::volumeOf(const Part &part) const {
    const int all = _volume * (_fade.value() + 1) >> 7;
    return (part.volume + 1) * all >> 7;
}

void ImuseSequencer::sendVolume(Part &part) {
    const int volume = volumeOf(part);
    if (!volume)
        silence(part);
    if (part.channel != kNoChannel && (part.channel != kDrumChannel || _drums == &part))
        send(kControl, part.channel, kVolume, volume);
}

void ImuseSequencer::sendVolumes() {
    for (Part &part : _parts)
        sendVolume(part);
}

void ImuseSequencer::sendBend(const Part &part) {
    if (part.channel == kDrumChannel || part.channel == kNoChannel)
        return;
    // Worked out in 1/256ths of a semitone, of which the wheel has two to each step.
    const int bend = std::clamp((part.bend * part.bendRange >> 5) * 2 + 0x2000, 0, 0x3fff);
    send(kBend, part.channel, bend & 0x7f, bend >> 7);
}

void ImuseSequencer::sendSettings(Part &part) {
    sendVolume(part);
    if (part.channel == kDrumChannel || part.channel == kNoChannel)
        return;
    rank(part);
    send(kProgram, part.channel, part.program, 0);
    sendControl(part, kPan, part.pan);
    sendControl(part, kModulation, part.modulation);
    sendBend(part);
}

// The drums' channel is told nothing but a volume.
void ImuseSequencer::sendControl(const Part &part, int number, int value) {
    if (part.channel != kDrumChannel && part.channel != kNoChannel)
        send(kControl, part.channel, number, value);
}

void ImuseSequencer::send(int kind, int channel, int data1, int data2) const {
    _sink(uint8_t(kind | channel), uint8_t(data1), uint8_t(data2));
}

void ImuseSequencer::step() {
    if (!_fade.step())
        return;
    if (_fade.value())
        sendVolumes();
    else
        stop();
}

void ImuseSequencer::restate() {
    endNotes();
    for (int channel = 0; channel < 16; ++channel) {
        send(kControl, channel, kBankHigh, 0);
        send(kProgram, channel, 0, 0);
        send(kControl, channel, kParameterHigh, 0);
        send(kControl, channel, kParameterLow, 0);
        send(kControl, channel, kDataHigh, kDeviceBendRange);
    }
    for (Part &part : _parts)
        sendSettings(part);
}

ImusePlayer::ImusePlayer(MidiPlayer::MakeSynth makeSynth)
    : _makeSynth(std::move(makeSynth)), _sequencer([this](uint8_t status, uint8_t data1, uint8_t data2) {
          if (_synth)
              _synth->send(status, data1, data2);
      }) {
}

void ImusePlayer::start(std::shared_ptr<const MidiTracks> music) {
    const std::scoped_lock lock(_mutex);
    _sequencer.start(std::move(music));
}

void ImusePlayer::stop() {
    const std::scoped_lock lock(_mutex);
    _sequencer.stop();
}

bool ImusePlayer::playing() const {
    const std::scoped_lock lock(_mutex);
    return _sequencer.playing();
}

ImusePlayer::Place ImusePlayer::place() const {
    const std::scoped_lock lock(_mutex);
    return _sequencer.place();
}

bool ImusePlayer::jump(const Place &to, bool sustain) {
    const std::scoped_lock lock(_mutex);
    return _sequencer.jump(to, sustain);
}

void ImusePlayer::setHook(int id) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setHook(id);
}

void ImusePlayer::fade(int volume, int steps) {
    const std::scoped_lock lock(_mutex);
    _sequencer.fade(volume, steps);
}

void ImusePlayer::setVolume(int volume) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setVolume(volume);
}

void ImusePlayer::setSpeed(double speed) {
    const std::scoped_lock lock(_mutex);
    _sequencer.setSpeed(speed);
}

void ImusePlayer::read(int16_t *out, int frames, int rate) {
    const std::scoped_lock lock(_mutex);
    if (!_synth || _synth->rate() != rate) {
        _synth = _makeSynth(rate);
        _sequencer.restate();
    }
    renderInTime(
        _synth.get(), out, frames, rate, _mix, [this] { return _sequencer.untilNext(); },
        [this](double seconds) { _sequencer.advance(seconds); });
}

} // namespace reluva::audio
