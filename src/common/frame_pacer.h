// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include <cstdint>

namespace reluva {
/** Presentation limiter, independent of simulation time. Nanosecond timestamps
 * come from a monotonic wall clock. No catch-up bursts after late frames.
 */
class FramePacer {
public:
    /** Clear the previous presentation boundary. */
    void reset() {
        _last = 0;
        _valid = false;
    }
    /** Time to wait before the next presentation; zero means present now. */
    uint64_t wait(uint64_t now, int fps) const {
        if (!_valid || fps < 15 || fps > 360 || now < _last)
            return 0;
        const uint64_t interval = (1000000000ULL + uint64_t(fps) - 1) / uint64_t(fps);
        const auto elapsed = now - _last;
        return elapsed < interval ? interval - elapsed : 0;
    }
    /** Record actual submission time after any limiter wait. */
    void submitted(uint64_t now) {
        _last = now;
        _valid = true;
    }

private:
    uint64_t _last = 0;
    bool _valid = false;
};

/** Clamp an explicit limit to a supported range. Zero retains engine defaults.
 * Reject unsupported low rates instead of silently slowing simulation.
 */
inline int supportedFps(int requested, int minimum, int maximum) {
    if (minimum < 15 || maximum < minimum || maximum > 360 || requested < minimum || requested > 360)
        return 0;
    return requested > maximum ? maximum : requested;
}
} // namespace reluva
