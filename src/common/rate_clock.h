// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once

#include <cstdint>
#include <mutex>

namespace reluva {

/**
 * A clock that runs at a rate of real time: a game's, slowed or hurried
 * (the player's Game Speed). It moves on from where it was when the rate
 * changes, so it never jumps or goes back. Before any rate is set it reads
 * the real time it's given. Thread-safe.
 */
class RateClock {
public:
    /** Its time at real time `now`, in the same units. */
    uint64_t time(uint64_t now) const {
        std::lock_guard<std::mutex> lock(_mutex);
        return at(now);
    }
    /** Runs at `rate` (above 0: 1 is real time) from `now`. */
    void setRate(uint64_t now, double rate) {
        std::lock_guard<std::mutex> lock(_mutex);
        _base = at(now);
        _from = now;
        _rate = rate > 0 ? rate : 1;
    }
    double rate() const {
        std::lock_guard<std::mutex> lock(_mutex);
        return _rate;
    }

private:
    uint64_t at(uint64_t now) const {
        // A real time before the last change (another thread's, read
        // earlier) counts as the change's.
        const uint64_t since = now > _from ? now - _from : 0;
        return _base + (_rate == 1 ? since : uint64_t(double(since) * _rate));
    }

    mutable std::mutex _mutex;
    uint64_t _base = 0; // its time at _from
    uint64_t _from = 0;
    double _rate = 1;
};

} // namespace reluva
