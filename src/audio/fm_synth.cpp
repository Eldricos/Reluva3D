// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The chip's registers are from Yamaha's published YMF262 data sheet.

#include "audio/fm_synth.h"

#include "audio/midi_file.h"
#include "common/maths.h"

#include <opl3.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

namespace reluva::audio {

namespace {

constexpr double kChipRate = 49716;
constexpr uint8_t kVibrato = 0x40;
constexpr uint8_t kKeyOn = 0x20;
constexpr int kPerBank = 9; // voices to a register bank
constexpr double kStepDb = 0.75;
constexpr int kQuietest = 63;
// The chip leaves room for all its voices at their loudest; music hardly
// uses it, and this brings it to about a sampled instrument's level.
constexpr float kOutputGain = 3.0f / 32768;
// Hats: a closed one stops an open one.
constexpr int kFirstHat = 42;
constexpr int kLastHat = 46;

bool isHat(int key) {
    return key == kFirstHat || key == 44 || key == kLastHat;
}

// A controller's or velocity's attenuation, its square being the gain.
double attenuation(int value) {
    return value > 0 ? -40 * maths::log10(value / 127.0) : 96;
}

} // namespace

struct FMSynth::Chip {
    opl3_chip opl;
};

FMSynth::FMSynth(int rate) : MidiSynth(rate), _chip(std::make_unique<Chip>()) {
    _written.fill(-1);
    OPL3_Reset(&_chip->opl, uint32_t(rate));
    OPL3_WriteReg(&_chip->opl, 0x105, 1); // as an OPL3, not an OPL2
}

FMSynth::~FMSynth() = default;

void FMSynth::writeRegister(int reg, uint8_t value) {
    // A tune's start sets every channel up again. Each write takes the chip
    // two samples, so all those that change nothing would keep its first
    // notes waiting for some 40 ms.
    if (std::exchange(_written[size_t(reg)], value) == value)
        return;
    // Buffered, as the chip takes them no faster: a key let go and pressed
    // again between two samples would otherwise not be noticed.
    OPL3_WriteRegBuffered(&_chip->opl, uint16_t(reg), value);
}

void FMSynth::write(int voice, int reg, uint8_t value) {
    writeRegister(voice / kPerBank * 0x100 + reg + voice % kPerBank, value);
}

void FMSynth::writeOperator(int voice, int reg, bool carrier, uint8_t value) {
    const int column = voice % kPerBank;
    const int slot = column / 3 * 8 + column % 3 + (carrier ? 3 : 0);
    writeRegister(voice / kPerBank * 0x100 + reg + slot, value);
}

void FMSynth::writeSettings(int index) {
    const Voice &v = _voices[size_t(index)];
    const Channel &c = channel(v.channel);
    const FMInstrument &i = *v.instrument;
    const double db = attenuation(v.velocity) + attenuation(c.volume) + attenuation(c.expression);
    const auto quieter = [&](uint8_t level) {
        const int steps = int(std::lround((level & 0x3f) + db / kStepDb));
        return uint8_t((level & 0xc0) | std::min(steps, kQuietest));
    };
    const bool joined = i.feedback & 1;
    writeOperator(index, 0x40, false, joined ? quieter(i.modulator.level) : i.modulator.level);
    writeOperator(index, 0x40, true, quieter(i.carrier.level));
    const uint8_t vibrato = c.modulation >= 32 ? kVibrato : 0;
    writeOperator(index, 0x20, false, i.modulator.flags | vibrato);
    writeOperator(index, 0x20, true, i.carrier.flags | vibrato);
    // The chip has a left and a right switch for each voice, no more.
    const uint8_t sides = c.pan < 40 ? 0x10 : c.pan > 87 ? 0x20 : 0x30;
    write(index, 0xc0, i.feedback | sides);
}

void FMSynth::writePitch(int index) {
    const Voice &v = _voices[size_t(index)];
    const double frequency = 440 * maths::pow(2.0, (v.playing - 69 + double(channel(v.channel).bend)) / 12);
    double number = frequency * (1 << 20) / kChipRate;
    int block = 0;
    while (number >= 1023.5 && block < 7) {
        number /= 2;
        ++block;
    }
    const int rounded = std::min(int(std::lround(number)), 1023);
    write(index, 0xa0, uint8_t(rounded));
    write(index, 0xb0, uint8_t((v.down || v.held ? kKeyOn : 0) | block << 2 | rounded >> 8));
}

int FMSynth::freeVoice() const {
    // One let go of longest ago, or else the one held longest.
    int best = 0;
    const auto rank = [&](const Voice &v) { return std::pair(v.down || v.held, v.since); };
    for (int i = 1; i < int(_voices.size()); ++i)
        if (rank(_voices[size_t(i)]) < rank(_voices[size_t(best)]))
            best = i;
    return best;
}

void FMSynth::noteOn(int index, int key, int velocity) {
    const FMInstrument *instrument = &fmInstruments()[size_t(channel(index).program)];
    int playing = key;
    if (index == kDrumChannel) {
        if (key < kFirstFMDrum || key > kLastFMDrum)
            return;
        const FMDrum &drum = fmDrums()[size_t(key - kFirstFMDrum)];
        instrument = &fmDrumInstruments()[drum.instrument];
        playing = drum.key;
    }
    for (int i = 0; i < int(_voices.size()); ++i) {
        const Voice &v = _voices[size_t(i)];
        const bool sameNote = v.key == key || (index == kDrumChannel && isHat(v.key) && isHat(key));
        if (v.instrument && v.channel == index && sameNote && (v.down || v.held))
            release(i);
    }
    const int chosen = freeVoice();
    if (_voices[size_t(chosen)].down || _voices[size_t(chosen)].held)
        release(chosen);
    Voice &v = _voices[size_t(chosen)];
    v = {instrument, index, key, std::clamp(playing + instrument->transpose, 0, 127), velocity, true, false, ++_clock};
    for (const bool carrier : {false, true}) {
        const FMOperator &o = carrier ? instrument->carrier : instrument->modulator;
        writeOperator(chosen, 0x60, carrier, o.attack);
        writeOperator(chosen, 0x80, carrier, o.sustain);
        writeOperator(chosen, 0xe0, carrier, o.wave);
    }
    writeSettings(chosen);
    writePitch(chosen);
}

void FMSynth::release(int index) {
    Voice &v = _voices[size_t(index)];
    v.down = false;
    v.held = false;
    v.since = ++_clock;
    writePitch(index);
}

void FMSynth::cut(int index) {
    // Released as fast as the chip can.
    writeOperator(index, 0x80, false, 0xff);
    writeOperator(index, 0x80, true, 0xff);
    release(index);
}

void FMSynth::noteOff(int index, int key) {
    // Drums ring for as long as they do, however short the note.
    if (index == kDrumChannel)
        return;
    for (int i = 0; i < int(_voices.size()); ++i) {
        Voice &v = _voices[size_t(i)];
        if (!v.down || v.channel != index || v.key != key)
            continue;
        if (channel(index).sustain) {
            v.down = false;
            v.held = true;
        } else {
            release(i);
        }
    }
}

void FMSynth::channelChanged(int index) {
    for (int i = 0; i < int(_voices.size()); ++i) {
        const Voice &v = _voices[size_t(i)];
        if (!v.instrument || v.channel != index)
            continue;
        if (v.held && !channel(index).sustain)
            release(i);
        // A note keeps the instrument it began with.
        writeSettings(i);
        writePitch(i);
    }
}

void FMSynth::releaseNotes(int index) {
    for (int i = 0; i < int(_voices.size()); ++i)
        if (_voices[size_t(i)].channel == index && _voices[size_t(i)].down)
            noteOff(index, _voices[size_t(i)].key);
}

void FMSynth::cutNotes(int index) {
    for (int i = 0; i < int(_voices.size()); ++i)
        if (_voices[size_t(i)].instrument && _voices[size_t(i)].channel == index)
            cut(i);
}

int FMSynth::voices() const {
    return int(std::count_if(_voices.begin(), _voices.end(), [](const Voice &v) { return v.down || v.held; }));
}

void FMSynth::render(float *out, size_t frames, float gain) {
    for (size_t i = 0; i < frames; ++i) {
        int16_t frame[2];
        OPL3_GenerateResampled(&_chip->opl, frame);
        out[i * 2] += float(frame[0]) * kOutputGain * gain;
        out[i * 2 + 1] += float(frame[1]) * kOutputGain * gain;
    }
}

} // namespace reluva::audio
