// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's driver (0857:802a). What each register does is from
// Yamaha's published YM3812 data sheet.

#include "engines/carmen/audio/adlib.h"

#include <algorithm>
#include <utility>

namespace reluva::carmen {

namespace {

// Registers, a voice's or an operator's from here on.
constexpr int kTest = 0x01;
constexpr int kFlags = 0x20;
constexpr int kLevel = 0x40;
constexpr int kAttack = 0x60;
constexpr int kSustain = 0x80;
constexpr int kPitch = 0xa0;
constexpr int kPitchAndKey = 0xb0;
constexpr int kDrums = 0xbd;
constexpr int kFeedback = 0xc0;
constexpr int kWave = 0xe0;

constexpr uint8_t kChooseWaves = 0x20; // in the test register
constexpr uint8_t kKeyOn = 0x20;
constexpr uint8_t kBothHeard = 0x01; // in the feedback's: the modulator isn't only the carrier's
constexpr int kQuietest = 0x3f;      // of a level, whose top two bits are something else

// Which operators each voice has (1776:0192).
constexpr std::array<int, 9> kModulators = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0a, 0x10, 0x11, 0x12};
constexpr int kToCarrier = 3;

// The chip's numbers for an octave's keys (1776:0030), the first being key 31's.
constexpr std::array<int, 12> kPitches = {0x200, 0x21e, 0x23f, 0x261, 0x285, 0x2ab,
                                          0x2d4, 0x300, 0x32e, 0x35e, 0x390, 0x3c7};
constexpr int kFirstKey = 31;
constexpr int kOctave = int(kPitches.size());

// An exclusive message for the driver, but for its last two bytes: what to do, and with what.
constexpr std::array<uint8_t, 4> kForDriver = {0x00, 0x00, 0x34, 0x01};
constexpr uint8_t kTranspose = 0;
constexpr uint8_t kChannelOff = 1;
constexpr uint8_t kChannelOn = 2;

} // namespace

AdLib::AdLib(const Instruments &instruments, Write write) : _instruments(instruments), _write(std::move(write)) {
    this->write(kTest, 0);
    this->write(kDrums, 0);
    this->write(kTest, kChooseWaves);
    reset();
}

void AdLib::write(int reg, uint8_t value) {
    _registers[size_t(reg)] = value;
    _write(uint8_t(reg), value);
}

// By 0857:813e.
void AdLib::reset() {
    for (int voice = 0; voice < kVoices; ++voice) {
        write(kPitch + voice, 0);
        write(kPitchAndKey + voice, 0);
    }
    _channelsOn = 0xffff;
    _transpose = 0;
    // A part that names no instrument has its channel's own.
    for (size_t channel = 0; channel < _programs.size(); ++channel)
        _programs[channel] = channel < _instruments.size() ? uint8_t(channel) : 0;
    _voices = {};
}

void AdLib::message(const audio::MidiEvent &event) {
    switch (event.kind()) {
    case 0x80:
        noteOff(event.channel(), event.data1);
        break;
    case 0x90:
        if (event.data2)
            noteOn(event.channel(), event.data1, event.data2);
        else
            noteOff(event.channel(), event.data1);
        break;
    case 0xc0:
        if (event.data1 < _instruments.size())
            _programs[size_t(event.channel())] = event.data1;
        break;
    default:
        break;
    }
}

// By 0857:80f4.
void AdLib::message(const audio::MidiExclusive &exclusive) {
    const std::vector<uint8_t> &data = exclusive.data;
    if (data.size() < kForDriver.size() + 2 || !std::equal(kForDriver.begin(), kForDriver.end(), data.begin()))
        return;
    const uint8_t value = data[5];
    const auto channel = uint16_t(1 << (value & 15));
    switch (data[4]) {
    case kTranspose:
        _transpose = int8_t(value);
        break;
    case kChannelOff:
        _channelsOn &= uint16_t(~channel);
        break;
    case kChannelOn:
        _channelsOn |= channel;
        break;
    default:
        break;
    }
}

// By 0857:815c.
void AdLib::setVolume(int volume) {
    _least = volume >= kLoudest ? 0 : kQuietest - 4 * std::max(volume, 0);
    for (int voice = 0; voice < kVoices; ++voice) {
        quieten(kModulators[size_t(voice)] + kToCarrier);
        if (_registers[size_t(kFeedback + voice)] & kBothHeard)
            quieten(kModulators[size_t(voice)]);
    }
}

// A note that's quietened stays so, whatever the volume is after.
void AdLib::quieten(int slot) {
    const uint8_t level = _registers[size_t(kLevel + slot)];
    if ((level & kQuietest) < _least)
        write(kLevel + slot, uint8_t((level & ~kQuietest) | _least));
}

// By 0857:8263.
void AdLib::noteOn(int channel, int key, int velocity) {
    if (_least == kQuietest || !(_channelsOn >> channel & 1))
        return;
    const int voice = freeVoice();
    if (voice < 0)
        return;
    const audio::FMInstrument &instrument = _instruments[_programs[size_t(channel)]];
    const int slot = kModulators[size_t(voice)];
    write(kFeedback + voice, instrument.feedback);
    writeOperator(slot, instrument.modulator, instrument.feedback & kBothHeard, velocity);
    writeOperator(slot + kToCarrier, instrument.carrier, true, velocity);
    _voices[size_t(voice)] = {uint8_t(key), uint8_t(channel)};

    int from = key - kFirstKey + _transpose;
    while (from < 0)
        from += kOctave;
    const int pitch = kPitches[size_t(from % kOctave)];
    write(kPitch + voice, uint8_t(pitch));
    write(kPitchAndKey + voice, uint8_t(from / kOctave << 2 | pitch >> 8 | kKeyOn));
}

// By 0857:82d4: the first voice that has the key, if more do.
void AdLib::noteOff(int channel, int key) {
    for (int voice = 0; voice < kVoices; ++voice) {
        Voice &v = _voices[size_t(voice)];
        if (v.key != key || v.channel != channel)
            continue;
        v.key = 0;
        write(kPitchAndKey + voice, uint8_t(_registers[size_t(kPitchAndKey + voice)] & ~kKeyOn));
        return;
    }
}

// By 0857:84b6; with none free, the note isn't played.
int AdLib::freeVoice() {
    int found = -1;
    for (size_t i = 0; i < _voices.size() && found < 0; ++i) {
        const size_t voice = (_nextVoice + i) % _voices.size();
        if (!_voices[voice].key)
            found = int(voice);
    }
    // One on from where it was, not from the one found.
    _nextVoice = (_nextVoice + 1) % _voices.size();
    return found;
}

// By 0857:8361. An operator that isn't heard itself keeps its level, which is how much it bends the other.
void AdLib::writeOperator(int slot, const audio::FMOperator &op, bool heard, int velocity) {
    write(kFlags + slot, op.flags);
    uint8_t level = op.level;
    if (heard) {
        const int by = ((level & kQuietest) + 0x40) * 0xe1 / (velocity + 0xa1);
        const int quieter = std::max(std::clamp(by, 0x40, 0x7f) - 0x40, _least);
        level = uint8_t((level & ~kQuietest) | quieter);
    }
    write(kLevel + slot, level);
    write(kAttack + slot, op.attack);
    write(kSustain + slot, op.sustain);
    write(kWave + slot, op.wave);
}

} // namespace reluva::carmen
