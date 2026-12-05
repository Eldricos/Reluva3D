// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include <cstdint>

namespace reluva {
/** Simulation clock excluding suspension intervals. Caller serializes access. */
class PauseClock {
public:
    /** Freeze at a real monotonic timestamp; repeated calls are harmless. */
    void suspend(uint64_t now) {
        if (!_stopped) {
            _start = now;
            _stopped = true;
        }
    }
    /** Resume without advancing simulation by the suspension duration. */
    void resume(uint64_t now) {
        if (_stopped) {
            if (now >= _start)
                _total += now - _start;
            _stopped = false;
        }
    }
    /** Gameplay time at a monotonic timestamp. */
    uint64_t time(uint64_t now) const {
        const auto end = _stopped ? _start : now;
        return end >= _total ? end - _total : 0;
    }
    /** Total suspended time, including an active interval. */
    uint64_t paused(uint64_t now) const {
        return _total + (_stopped && now >= _start ? now - _start : 0);
    }
private:
    uint64_t _start = 0;
    uint64_t _total = 0;
    bool _stopped = false;
};
} // namespace reluva
