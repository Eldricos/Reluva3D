// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <functional>
#include <utility>

namespace reluva::familyfeud {

/**
 * The game's random numbers: its C library's formula, started anew from the
 * clock at nearly every draw, so that what's drawn follows from when
 * (docs/engines/familyfeud/systems/questions.md).
 */
class Random {
public:
    /** `clock` gives the game's count of ticks, asked as a draw is made. */
    explicit Random(std::function<uint16_t()> clock) : _clock(std::move(clock)) {}

    /** A whole number from 0 to `n` - 1, from the clock. */
    int byClock(int n) {
        _state = _clock();
        return next(n);
    }
    /** The same, going on from the last one drawn. */
    int next(int n) {
        _state = uint16_t(_state * 0xE5Du + 3); // (0xbc73)
        return (_state & 0x7FFF) % n;
    }

private:
    std::function<uint16_t()> _clock;
    uint16_t _state = 0;
};

} // namespace reluva::familyfeud
