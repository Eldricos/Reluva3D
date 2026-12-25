// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/random.h"

#include <cstdint>

namespace reluva::wof {

/**
 * The game's random numbers: Microsoft C's, which nothing seeds until a
 * person first chooses what to do in their turn.
 */
struct Chance {
    uint32_t seed = 1;     // what the C library starts with
    uint64_t waitedMs = 0; // how long people have taken to choose, since the program started

    /** A number from `low` to `high`, both included (0x0fe5). */
    int between(int low, int high) { return low + random::msvcRand(seed) % (high - low + 1); }

    /**
     * Starts again from the time waited. The original counts how often its
     * loop has gone round as it waits, which depends on the PC's speed.
     */
    void seedFromWait() { seed = uint16_t(waitedMs); }
};

} // namespace reluva::wof
