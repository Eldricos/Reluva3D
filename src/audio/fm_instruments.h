// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace reluva::audio {

/** One of the two operators of an FM instrument, as an OPL chip's registers take it. */
struct FMOperator {
    uint8_t flags;   // 0x20: tremolo, vibrato, sustain, faster when higher, and the frequency's multiple
    uint8_t level;   // 0x40: attenuation in 0.75 dB steps, more when higher in the top bits
    uint8_t attack;  // 0x60: attack and decay rates
    uint8_t sustain; // 0x80: the level decayed to (3 dB steps down), and the release rate
    uint8_t wave;    // 0xe0: the waveform
};

/** An instrument: the second operator's sound, which the first bends or, with feedback's lowest bit, joins. */
struct FMInstrument {
    FMOperator modulator;
    FMOperator carrier;
    uint8_t feedback; // 0xc0
    int8_t transpose; // semitones
};

/** A drum: the instrument it's played on, and at which key. */
struct FMDrum {
    uint8_t instrument; // into fmDrumInstruments()
    uint8_t key;
};

/** The drum keys there are sounds for. */
///@{
constexpr int kFirstFMDrum = 35;
constexpr int kLastFMDrum = 81;
///@}

/** General MIDI's 128 programs, its drums, and what those are played on. Reluva's own (docs/common/audio/fm.md). */
///@{
std::span<const FMInstrument, 128> fmInstruments();
std::span<const FMDrum, kLastFMDrum - kFirstFMDrum + 1> fmDrums();
std::span<const FMInstrument> fmDrumInstruments();
///@}

} // namespace reluva::audio
