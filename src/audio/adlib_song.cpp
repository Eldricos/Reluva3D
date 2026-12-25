// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Written from published descriptions of the format, and from Avoid the
// Noid's copy of AdLib's driver, read for the sums it does
// (docs/common/audio/adlib-song.md).

#include "audio/adlib_song.h"

#include "common/bytes.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

constexpr size_t kHeaderSize = 70;
constexpr size_t kInstrumentSize = 56;

constexpr uint8_t kTempo = 0xf0; // or another system message, passed over
constexpr uint8_t kLongDelay = 0xf8;
constexpr uint8_t kEnd = 0xfc;
constexpr int kLongDelayTicks = 240;
// How long a tempo message is, from 0xf0 to its 0xf7.
constexpr size_t kTempoSize = 6;

// The drums' channels; the bass drum has both of its voice's operators.
constexpr int kBassDrum = 6;
constexpr int kSnareDrum = 7;
constexpr int kTomTom = 8;

// The timer counts down from a divisor of its clock. The driver takes the
// clock as 1,193,180 Hz to work the divisor out, and no less than 19 ticks
// a second.
constexpr double kTimerHz = 1193182;
constexpr int kTimerSum = 1193180;
constexpr int kSlowest = 19;

constexpr int kStepsPerSemitone = 25;
constexpr int kNotes = 96; // the chip's eight octaves
constexpr int kNoBend = 0x2000;
constexpr int kLoudest = 127;

// The chip leaves room for all its voices at their loudest, which songs
// hardly use; this makes them as loud as MIDI music on it (fm_synth.cpp).
constexpr int kOutputGain = 3;

// An instrument's values for an operator, in the order they're stored.
enum Value {
    kKeyScaleLevel,
    kMultiple,
    kFeedback,
    kAttack,
    kSustain,
    kSustained,
    kDecay,
    kRelease,
    kLevel,
    kTremolo,
    kVibrato,
    kKeyScaleRate,
    kModulated, // the second operator by the first; else both are heard
    kWave,
};

// The slots of a voice's two operators, and a slot's place in the registers.
constexpr int modulator(int voice) {
    return voice / 3 * 6 + voice % 3;
}
constexpr int carrier(int voice) {
    return modulator(voice) + 3;
}
constexpr int slotOffset(int slot) {
    return slot / 6 * 8 + slot % 6;
}

// The slot of each drum's level: the snare, tom-tom, cymbal and hi-hat have one each.
constexpr int kDrumSlots[] = {15, 16, 14, 17, 13};

// What the driver starts each operator with.
constexpr std::array<uint8_t, 13> kPianoModulator = {1, 1, 3, 15, 5, 0, 1, 3, 15, 0, 0, 0, 1};
constexpr std::array<uint8_t, 13> kPianoCarrier = {0, 1, 1, 15, 7, 0, 2, 4, 0, 0, 0, 1, 0};
struct Drum {
    int slot;
    std::array<uint8_t, 13> values;
};
constexpr Drum kDrums[] = {
    {12, {0, 0, 0, 10, 4, 0, 8, 12, 11, 0, 0, 0, 1}}, {15, {0, 0, 0, 13, 4, 0, 6, 15, 0, 0, 0, 0, 1}},
    {16, {0, 12, 0, 15, 11, 0, 8, 5, 0, 0, 0, 0, 0}}, {14, {0, 4, 0, 15, 11, 0, 7, 5, 0, 0, 0, 0, 0}},
    {17, {0, 1, 0, 15, 11, 0, 5, 5, 0, 0, 0, 0, 0}},  {13, {0, 1, 0, 15, 11, 0, 7, 5, 0, 0, 0, 0, 0}}};
// The tom-tom's note to start with; the snare drum is always 7 above it.
constexpr int kTomTomNote = 24;
constexpr int kSnareAbove = 7;

// The chip's frequency number for each semitone, bent up by each step. The
// driver counts a semitone as 6% throughout, a little more than it is, and
// works in whole numbers, so its rounding is kept (0b86:04b5, 0b86:0546).
using PitchTable = std::array<std::array<int, 12>, kStepsPerSemitone>;
constexpr PitchTable makePitches() {
    PitchTable table{};
    for (int step = 0; step < kStepsPerSemitone; ++step) {
        // C's frequency times 200, 52088, on the chip's scale of eighths.
        uint32_t c = uint32_t(10000 + step * 4 * 6) * 52088 / (10000 * 25);
        c = (c << 14) * 9 / 111875;
        for (int &number : table[size_t(step)]) {
            number = int((c + 4) >> 3);
            c = c * 106 / 100;
        }
    }
    return table;
}
constexpr PitchTable kPitches = makePitches();

// Bytes after an event's status; none for what isn't a channel's.
size_t channelDataSize(uint8_t status) {
    switch (status & 0xf0) {
    case 0x80:
    case 0x90:
    case 0xb0:
    case 0xe0:
        return 2;
    case 0xa0:
    case 0xc0:
    case 0xd0:
        return 1;
    default:
        return 0;
    }
}

// The delay at `at`, which is moved past it; -1 if it isn't all there.
int readDelay(const std::vector<uint8_t> &events, size_t &at) {
    int ticks = 0;
    while (at < events.size() && events[at] == kLongDelay) {
        ticks += kLongDelayTicks;
        ++at;
    }
    if (at >= events.size())
        return -1;
    return ticks + events[at++];
}

// Whether every event is whole and the last is the end; adds up the ticks.
Error checkEvents(const std::vector<uint8_t> &events, uint32_t &ticks) {
    uint8_t status = 0;
    ticks = 0;
    for (size_t at = 0;;) {
        const int wait = readDelay(events, at);
        if (wait < 0 || at >= events.size())
            return Error::fail("cut short");
        ticks += uint32_t(wait);
        if (events[at] == kEnd)
            return Error::success();
        if (events[at] == kTempo) {
            const auto end = std::find(events.begin() + long(at), events.end(), 0xf7);
            if (end == events.end())
                return Error::fail("cut short");
            at = size_t(end - events.begin()) + 1;
            continue;
        }
        if (events[at] >= 0x80)
            status = events[at++];
        const size_t size = channelDataSize(status);
        if (size == 0)
            return Error::fail("an event isn't one the format has");
        if (events.size() - at < size)
            return Error::fail("cut short");
        at += size;
    }
}

} // namespace

Error readAdLibSong(std::span<const uint8_t> data, AdLibSong &out) {
    if (data.size() < kHeaderSize)
        return Error::fail("cut short");
    if (data[0] != 1 || data[1] != 0)
        return Error::fail("not an AdLib song of version 1.0");
    AdLibSong song;
    const auto name = data.subspan(6, 30);
    song.name.assign(name.begin(), std::find(name.begin(), name.end(), 0));
    song.ticksPerBeat = data[36];
    song.beatsPerMeasure = data[37];
    song.percussion = data[58] != 0;
    song.bendRange = std::clamp<int>(data[59], 1, 12);
    song.beatsPerMinute = readLE16(&data[60]);
    const size_t size = readLE32(&data[42]);
    if (size > data.size() - kHeaderSize)
        return Error::fail("cut short");
    const auto events = data.subspan(kHeaderSize, size);
    song.events.assign(events.begin(), events.end());
    if (Error e = checkEvents(song.events, song.ticks))
        return e;
    out = std::move(song);
    return Error::success();
}

std::vector<AdLibInstrument> readAdLibInstruments(std::span<const uint8_t> data) {
    std::vector<AdLibInstrument> instruments(data.size() / kInstrumentSize);
    size_t at = 0;
    for (AdLibInstrument &instrument : instruments)
        for (uint8_t &value : instrument) {
            value = data[at]; // the high byte isn't used
            at += 2;
        }
    return instruments;
}

AdLibSequencer::AdLibSequencer(AdLibSong song, std::vector<AdLibInstrument> instruments)
    : _song(std::move(song)), _instruments(std::move(instruments)) {
    _volumes.fill(kLoudest);
    setTempo(_song.beatsPerMinute);
}

void AdLibSequencer::write(int reg, int value) {
    _out->push_back({uint8_t(reg), uint8_t(value)});
}

bool AdLibSequencer::isDrum(int channel) const {
    return _song.percussion && channel >= kBassDrum;
}

void AdLibSequencer::setTempo(int beatsPerMinute) {
    const int rate = (beatsPerMinute & 0xffff) * _song.ticksPerBeat / 60;
    // A tempo of 0 leaves the timer at its slowest, a divisor of 65,536.
    const int divisor = rate ? kTimerSum / std::max(rate, kSlowest) : 0x10000;
    _tickRate = kTimerHz / std::max(divisor, 1);
}

void AdLibSequencer::setUp() {
    write(0x01, 0x20); // waveforms can be chosen
    write(0x08, 0);
    if (_song.percussion) {
        for (int voice = kBassDrum; voice <= kTomTom; ++voice) {
            write(0xa0 + voice, 0);
            write(0xb0 + voice, 0);
        }
        setPitch(kTomTom, kTomTomNote, false);
        setPitch(kSnareDrum, kTomTomNote + kSnareAbove, false);
    }
    for (int voice = 0; voice < 9; ++voice) {
        setSlot(modulator(voice), kPianoModulator, 0);
        setSlot(carrier(voice), kPianoCarrier, 0);
    }
    if (_song.percussion)
        for (const Drum &drum : kDrums)
            setSlot(drum.slot, drum.values, 0);
    writeDrums();
}

int AdLibSequencer::step(std::vector<Write> &out) {
    _out = &out;
    if (!_started) {
        _started = true;
        setUp();
        const int wait = delay();
        _start = _at;
        if (wait)
            return wait;
    }
    while (_song.events[_at] != kEnd) {
        event();
        if (const int wait = delay())
            return wait;
    }
    // The song starts again a tick later, its first delay left out (0b33:0291).
    ++_timesPlayed;
    _at = _start;
    return 1;
}

int AdLibSequencer::delay() {
    return readDelay(_song.events, _at);
}

void AdLibSequencer::event() {
    const std::vector<uint8_t> &events = _song.events;
    if (events[_at] == kTempo) {
        const auto end = std::find(events.begin() + long(_at), events.end(), 0xf7);
        const size_t size = size_t(end - events.begin()) + 1 - _at;
        // A multiplier for the song's own tempo: whole, and 128ths.
        if (size == kTempoSize && events[_at + 1] == 0x7f && events[_at + 2] == 0) {
            const int tempo = _song.beatsPerMinute;
            setTempo(tempo * events[_at + 3] + ((tempo * events[_at + 4]) >> 7));
        }
        _at += size;
        return;
    }
    if (events[_at] >= 0x80)
        _status = events[_at++];
    const int first = events[_at];
    const size_t size = channelDataSize(_status);
    const int second = size > 1 ? events[_at + 1] : 0;
    _at += size;
    const int channel = _status & 0x0f;
    if (channel >= (_song.percussion ? kChannels : 9))
        return;
    switch (_status & 0xf0) {
    case 0x80:
        noteOff(channel);
        break;
    case 0x90:
        if (second == 0) {
            noteOff(channel);
            break;
        }
        if (_velocity[size_t(channel)] != second) {
            _velocity[size_t(channel)] = second;
            setVolume(channel, second);
        }
        noteOn(channel, first);
        break;
    case 0xa0: // here a volume, which the next note's may leave be
        setVolume(channel, first);
        break;
    case 0xc0:
        setInstrument(channel, first);
        break;
    case 0xe0:
        setBend(channel, first + second * 128);
        break;
    default: // controllers and pressure: the driver has no use for them
        break;
    }
}

void AdLibSequencer::noteOn(int channel, int note) {
    note = std::max(note - 12, 0);
    if (!isDrum(channel)) {
        setPitch(channel, note, true);
        return;
    }
    if (channel == kBassDrum) {
        setPitch(kBassDrum, note, false);
    } else if (channel == kTomTom) {
        // The snare drum, cymbal and hi-hat have no pitch but the tom-tom's.
        setPitch(kTomTom, note, false);
        setPitch(kSnareDrum, note + kSnareAbove, false);
    }
    _drums |= 0x10 >> (channel - kBassDrum);
    writeDrums();
}

void AdLibSequencer::noteOff(int channel) {
    if (isDrum(channel)) {
        _drums &= ~(0x10 >> (channel - kBassDrum));
        writeDrums();
    } else {
        setPitch(channel, _voices[size_t(channel)].note, false);
    }
}

void AdLibSequencer::silence(std::vector<Write> &out) {
    _out = &out;
    for (int channel = 0; channel < (_song.percussion ? kChannels : 9); ++channel)
        noteOff(channel);
}

void AdLibSequencer::setVolume(int channel, int volume) {
    const int slot = isDrum(channel) ? kDrumSlots[channel - kBassDrum] : carrier(channel);
    _volumes[size_t(slot)] = std::min(volume, kLoudest);
    writeLevel(slot);
}

void AdLibSequencer::setInstrument(int channel, int index) {
    if (index >= int(_instruments.size()))
        return;
    const std::span<const uint8_t, 28> values = _instruments[size_t(index)];
    const auto first = values.subspan<0, 13>();
    const auto second = values.subspan<13, 13>();
    if (isDrum(channel) && channel != kBassDrum) {
        setSlot(kDrumSlots[channel - kBassDrum], first, values[26]);
    } else {
        setSlot(modulator(channel), first, values[26]);
        setSlot(carrier(channel), second, values[27]);
    }
}

void AdLibSequencer::setBend(int channel, int bend) {
    if (isDrum(channel) && channel != kBassDrum)
        return;
    // In steps, rounded towards no bend; then as whole semitones and steps up.
    const int steps = (std::min(bend, 0x3fff) - kNoBend) * _song.bendRange * kStepsPerSemitone / kNoBend;
    const int notes = steps >= 0 ? steps / kStepsPerSemitone : -((kStepsPerSemitone - 1 - steps) / kStepsPerSemitone);
    Voice &voice = _voices[size_t(channel)];
    voice.bentNotes = notes;
    voice.bentSteps = steps - notes * kStepsPerSemitone;
    setPitch(channel, voice.note, voice.on);
}

void AdLibSequencer::setPitch(int index, int note, bool on) {
    Voice &voice = _voices[size_t(index)];
    voice.note = note;
    voice.on = on;
    const int bent = std::clamp(note + voice.bentNotes, 0, kNotes - 1);
    const int number = kPitches[size_t(voice.bentSteps)][size_t(bent % 12)];
    write(0xa0 + index, number & 0xff);
    write(0xb0 + index, (on ? 0x20 : 0) | bent / 12 << 2 | number >> 8);
}

void AdLibSequencer::setSlot(int slot, std::span<const uint8_t, 13> values, int wave) {
    auto &kept = _slots[size_t(slot)];
    std::ranges::copy(values, kept.begin());
    kept[kWave] = wave & 3;
    const int at = slotOffset(slot);
    const auto bit = [&](Value value, int set) { return kept[value] ? set : 0; };
    writeLevel(slot);
    // The first operator's half of the voice's own register.
    if (slot % 6 < 3)
        write(0xc0 + slot / 6 * 3 + slot % 3, kept[kFeedback] * 2 | (kept[kModulated] ? 0 : 1));
    write(0x60 + at, kept[kAttack] << 4 | (kept[kDecay] & 0x0f));
    write(0x80 + at, kept[kSustain] << 4 | (kept[kRelease] & 0x0f));
    write(0x20 + at, bit(kTremolo, 0x80) | bit(kVibrato, 0x40) | bit(kSustained, 0x20) | bit(kKeyScaleRate, 0x10) |
                         (kept[kMultiple] & 0x0f));
    write(0xe0 + at, kept[kWave]);
}

void AdLibSequencer::writeLevel(int slot) {
    const auto &values = _slots[size_t(slot)];
    // The volume scales how far the level is above silence (0b86:08ec).
    const int loudness = 63 - (values[kLevel] & 63);
    const int level = 63 - (2 * loudness * _volumes[size_t(slot)] + 127) / 254;
    write(0x40 + slotOffset(slot), values[kKeyScaleLevel] << 6 | level);
}

void AdLibSequencer::writeDrums() {
    write(0xbd, (_song.percussion ? 0x20 : 0) | _drums);
}

double adLibSongSeconds(const AdLibSong &song) {
    AdLibSequencer sequencer(song, {});
    std::vector<AdLibSequencer::Write> writes;
    double seconds = 0;
    while (true) {
        writes.clear();
        const int ticks = sequencer.step(writes);
        if (sequencer.timesPlayed())
            return seconds;
        seconds += ticks / sequencer.tickRate();
    }
}

AdLibPlayer::AdLibPlayer(AdLibSong song, std::vector<AdLibInstrument> instruments, int rate, int loops)
    : _sequencer(std::move(song), std::move(instruments)), _chip(rate), _rate(rate), _loops(loops) {
}

bool AdLibPlayer::ended() const {
    return _loops && _sequencer.timesPlayed() >= _loops;
}

void AdLibPlayer::write() {
    for (const auto &w : _writes)
        _chip.write(w.reg, w.value);
}

int AdLibPlayer::read(int16_t *out, int samples) {
    const bool held = _held;
    if (held && !_silenced) {
        _writes.clear();
        _sequencer.silence(_writes);
        write();
    }
    _silenced = held;
    int written = 0;
    while (written < samples) {
        while (!held && _untilStep < 1 && !ended()) {
            _writes.clear();
            const int ticks = _sequencer.step(_writes);
            if (ended())
                _sequencer.silence(_writes);
            write();
            _untilStep += ticks * _rate / _sequencer.tickRate();
        }
        if (ended())
            break;
        // Notes let go of die away, held or not.
        out[written++] = int16_t(std::clamp(_chip.next()[0] * kOutputGain, -32768, 32767));
        if (!held)
            --_untilStep;
    }
    return written;
}

} // namespace reluva::audio
