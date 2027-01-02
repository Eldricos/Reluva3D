// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How an old sound card's output stage coloured what it played, put on
// Reluva's mix on its way out (docs/common/audio/vintage.md): its DAC's
// steps, its output filter and its hiss. A character to choose, not a copy
// of a card's sound.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <string_view>

namespace reluva::audio {

/** The output stage of a card, by what's heard of it. */
struct Vintage {
    std::string_view id; // the sound_character setting's value: "sbpro"
    std::string_view name;
    bool mono = false; // one DAC for both sides
    int bits = 16;     // of its DAC: each sample to its step
    double lowPassHz = 0;
    double hissDb = -200; // below full scale
};

/** The characters offered, in the order a list gives them. */
const std::array<Vintage, 3> &vintageCharacters();

/** The character a sound_character setting names: none for "off", and for a value none has. */
std::optional<Vintage> vintageFromSetting(std::string_view value);

/**
 * A character at work on a stereo stream at one rate: keeps its filters'
 * state and its hiss's generator from one block to the next. Not thread
 * safe: the mixer's lock covers it.
 */
class VintageStage {
public:
    VintageStage(const Vintage &character, int rate);
    /** Colours `frames` stereo frames in place, each side in 16-bit units, unclamped. */
    void process(int32_t *samples, int frames);

private:
    Vintage _character;
    double _alpha = 1;              // each of the two poles' share of the new sample
    std::array<double, 4> _poles{}; // left's two, then right's
    int32_t _hiss = 0;              // its largest, in 16-bit units
    std::mt19937 _random{0x5b16u};  // the same hiss every run
};

} // namespace reluva::audio
