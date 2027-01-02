// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/vintage.h"

#include "common/maths.h"
#include "common/random.h"

#include <algorithm>

namespace reluva::audio {

namespace {

// Every number is a guess at what's heard, as no card's output was
// measured here: docs/common/audio/vintage.md.
constexpr std::array<Vintage, 3> kCharacters = {{
    {"sb20", "Sound Blaster 2.0", true, 8, 6000, -56},
    {"sbpro", "Sound Blaster Pro", false, 8, 8000, -60},
    {"sb16", "Sound Blaster 16", false, 16, 16000, -72},
}};

constexpr double kPi = 3.14159265358979323846;

} // namespace

const std::array<Vintage, 3> &vintageCharacters() {
    return kCharacters;
}

std::optional<Vintage> vintageFromSetting(std::string_view value) {
    for (const Vintage &v : kCharacters)
        if (v.id == value)
            return v;
    return std::nullopt;
}

VintageStage::VintageStage(const Vintage &character, int rate) : _character(character) {
    // Two one-pole filters one after the other: 12 dB an octave above the
    // corner, as an output stage's simple filters fall.
    if (character.lowPassHz > 0 && rate > 0)
        _alpha = 1 - maths::exp(-2 * kPi * character.lowPassHz / rate);
    _hiss = int32_t(32767 * maths::pow(10.0, character.hissDb / 20));
}

void VintageStage::process(int32_t *samples, int frames) {
    const int shift = 16 - std::clamp(_character.bits, 1, 16);
    for (int f = 0; f < frames; ++f) {
        int32_t *frame = samples + 2 * f;
        if (_character.mono)
            frame[0] = frame[1] = (frame[0] + frame[1]) / 2;
        for (int side = 0; side < 2; ++side) {
            // The DAC's steps: what it's sent, clipped to its range, less
            // its low bits.
            int32_t s = std::clamp<int32_t>(frame[side], -32768, 32767);
            s = (s >> shift) * (1 << shift);
            double &first = _poles[size_t(2 * side)];
            double &second = _poles[size_t(2 * side + 1)];
            first += _alpha * (s - first);
            second += _alpha * (first - second);
            int32_t hiss = 0;
            if (_hiss > 0)
                hiss = random::between(_random, -_hiss, _hiss);
            frame[side] = int32_t(second) + hiss;
        }
    }
}

} // namespace reluva::audio
