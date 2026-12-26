// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva::jedi {

/**
 * The game's own random numbers, which all of a mission draws from in turn:
 * its files' numbers are tuned to them, and with them a fight can be
 * compared with the original's.
 */
class Dice {
public:
    /** @param seed Not 0, after which only 0 would come. */
    explicit Dice(uint32_t seed = kSeed) : _last(seed) {}

    uint32_t last() const { return _last; }

    /** The next number, of all 32 bits (0x8a0ce). */
    uint32_t roll() {
        _last = _last >> 1 ^ ((_last & 1) ? kTaps : 0);
        return _last;
    }

    /** From 0 to `most`, both included, which isn't below 0 (0x8a0ef). */
    int upTo(int most) {
        const uint32_t rolled = roll();
        if (rolled <= uint32_t(most))
            return int(rolled);
        return int((int64_t(most) * (rolled & 0xffff)) >> 16);
    }

    /** As far as `most` either way. */
    int about(int most) { return upTo(2 * most) - most; }

private:
    static constexpr uint32_t kSeed = 0x742389ac;
    static constexpr uint32_t kTaps = 0xa3000000;

    uint32_t _last;
};

} // namespace reluva::jedi
