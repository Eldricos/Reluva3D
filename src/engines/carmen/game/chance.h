// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/random.h"

#include <cstdint>

namespace reluva::carmen {

/** The game's random numbers: the same from the same seed as the original's (0857:0370). */
class Chance {
public:
    /** @param seed The original's is the PC's timer as it starts, 16 bits. */
    explicit Chance(uint32_t seed) : _seed(seed) {}

    /** A whole number from 0 to `most`. */
    int upTo(int most) {
        constexpr int kHighest = 0x7fff;
        int drawn = 0;
        do
            drawn = random::msvcRand(_seed) / (kHighest / (most + 1));
        while (drawn > most);
        return drawn;
    }

private:
    uint32_t _seed;
};

} // namespace reluva::carmen
