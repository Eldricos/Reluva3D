// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <random>

namespace reluva::cluemd {

/** The most a die shows. */
constexpr int kDie = 6;

/** What two dice show, or what's left of it to move by. */
struct Dice {
    int first = 0;
    int second = 0;
    int total() const { return first + second; }
};

/**
 * The game's luck: Reluva's own random numbers, or the original's, of which
 * there are few (docs/engines/cluemd/systems/playing.md).
 */
class Chance {
public:
    enum class Kind : uint8_t { kReluva, kOriginal };
    /** The original's seed is the hundredths of the second the program starts at: 0 to 99. */
    Chance(Kind kind, uint32_t seed);

    /** A whole number from 0 to `n` - 1. One draw. */
    int below(int n);
    /** Throws two dice. */
    Dice dice();
    /** A draw that decides nothing, which the original's have to keep in step. */
    void skip();

private:
    uint8_t original();

    Kind _kind;
    uint16_t _last = 0;
    std::mt19937 _generator;
};

} // namespace reluva::cluemd
