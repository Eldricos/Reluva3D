// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/midi_synth.h"

namespace reluva::audio {

namespace {

// Controllers, by MIDI's numbers.
enum Controller {
    kBankHigh = 0,
    kModulation = 1,
    kDataHigh = 6,
    kVolume = 7,
    kPan = 10,
    kExpression = 11,
    kBankLow = 32,
    kDataLow = 38,
    kSustain = 64,
    kUnregisteredLow = 98,
    kUnregisteredHigh = 99,
    kParameterLow = 100,
    kParameterHigh = 101,
    kAllSoundOff = 120,
    kResetControllers = 121,
    kAllNotesOff = 123, // and up: changes of mode, which let notes go too
};

constexpr int kNoParameter = 0x3fff;
constexpr int kBendRange = 0;

} // namespace

void MidiSynth::send(uint8_t status, uint8_t data1, uint8_t data2) {
    if (status < 0x80 || status >= 0xf0 || (data1 | data2) & 0x80)
        return;
    const int index = status & 15;
    Channel &c = _channels[size_t(index)];
    Bend &b = _bends[size_t(index)];
    switch (status & 0xf0) {
    case 0x80:
        noteOff(index, data1);
        break;
    case 0x90:
        if (data2)
            noteOn(index, data1, data2);
        else
            noteOff(index, data1);
        break;
    case 0xb0:
        control(index, data1, data2);
        break;
    case 0xc0:
        c.program = data1;
        channelChanged(index);
        break;
    case 0xe0:
        b.wheel = data1 | data2 << 7;
        c.bend = float(b.wheel - 0x2000) / 0x2000 * b.range;
        channelChanged(index);
        break;
    default: // pressure
        break;
    }
}

void MidiSynth::control(int index, int number, int value) {
    Channel &c = _channels[size_t(index)];
    Bend &b = _bends[size_t(index)];
    switch (number) {
    case kBankHigh:
        c.bank = (c.bank & 0xff) | value << 8;
        break;
    case kBankLow:
        c.bank = (c.bank & 0xff00) | value;
        break;
    case kModulation:
        c.modulation = value;
        break;
    case kVolume:
        c.volume = value;
        break;
    case kPan:
        c.pan = value;
        break;
    case kExpression:
        c.expression = value;
        break;
    case kSustain:
        c.sustain = value >= 64;
        break;
    case kUnregisteredLow:
    case kUnregisteredHigh:
        b.parameter = kNoParameter;
        break;
    case kParameterLow:
        b.parameter = (b.parameter & 0x3f80) | value;
        break;
    case kParameterHigh:
        b.parameter = (b.parameter & 0x7f) | value << 7;
        break;
    case kDataHigh:
    case kDataLow:
        if (b.parameter != kBendRange)
            return;
        // Semitones, then hundredths of one.
        b.range = number == kDataHigh ? float(value) : float(int(b.range)) + float(value) / 100;
        c.bend = float(b.wheel - 0x2000) / 0x2000 * b.range;
        break;
    case kResetControllers:
        c.modulation = 0;
        c.expression = 127;
        c.sustain = false;
        c.bend = 0;
        b.wheel = 0x2000;
        b.parameter = kNoParameter;
        break;
    case kAllSoundOff:
        cutNotes(index);
        return;
    default:
        if (number >= kAllNotesOff)
            releaseNotes(index);
        return;
    }
    channelChanged(index);
}

void MidiSynth::reset() {
    _channels.fill({});
    _bends.fill({});
    for (int i = 0; i < 16; ++i) {
        cutNotes(i);
        channelChanged(i);
    }
}

} // namespace reluva::audio
