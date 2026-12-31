// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva::tilepuzzle {

/** Turns the time that passes into the game's ticks, at full speed or slower. */
class Pace {
public:
    /** Starts at `now`, in milliseconds. */
    explicit Pace(uint64_t now) : _last(now) {}
    /** The ticks since it was last asked, at `percent` of full speed; what's left of one counts for the next. */
    int ticks(uint64_t now, int percent);

private:
    uint64_t _last;
    uint64_t _part = 0; // of a tick, in 100000ths
};

} // namespace reluva::tilepuzzle
