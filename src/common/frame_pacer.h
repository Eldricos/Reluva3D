// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
#include <cstdint>
#include <string>

namespace reluva {

/**
 * A presentation rate, exactly: `numerator` frames in `denominator`
 * seconds, so VGA's 70.086 Hz or NTSC's 59.94 Hz isn't rounded to a whole
 * number of nanoseconds a frame, which would drift from it.
 */
struct FrameRate {
    uint32_t numerator = 0; // 0: none
    uint32_t denominator = 1;

    /** `framesPerSecond` frames a second; none for 0 or less. */
    static FrameRate whole(int framesPerSecond) {
        return framesPerSecond > 0 ? FrameRate{uint32_t(framesPerSecond), 1} : FrameRate{};
    }
    /**
     * A decimal of up to three places ("60", "70.086", "59.94"); none for
     * anything else.
     */
    static FrameRate parse(const std::string &text);
    explicit operator bool() const { return numerator != 0 && denominator != 0; }
    /** Whole frames a second, rounded up: 71 for 70.086. */
    int rounded() const { return *this ? int((uint64_t(numerator) + denominator - 1) / denominator) : 0; }
    /** Its frames a second as a number, for showing. */
    double hz() const { return *this ? double(numerator) / double(denominator) : 0; }
    bool operator==(const FrameRate &) const = default;
};

/**
 * `rate`, where a game may be paced to it: none below `lowest` (which would
 * slow its simulation), `highest` above `highest`.
 */
FrameRate rateWithin(FrameRate rate, int lowest, int highest);

/**
 * Presentation limiter, independent of simulation time. Nanosecond
 * timestamps come from a monotonic wall clock. Frames keep to a grid at
 * the rate, so waking a little late from each wait doesn't slow the
 * average; a frame later than a quarter of a frame starts the grid again,
 * without catch-up bursts after it.
 */
class FramePacer {
public:
    /** Clear the previous presentation boundary. */
    void reset() {
        _due = 0;
        _fraction = 0;
        _valid = false;
    }
    /** Time to wait before the next presentation at `rate`; zero means present now. */
    uint64_t wait(uint64_t now, FrameRate rate) const;
    /** Record actual submission time after any limiter wait. */
    void submitted(uint64_t now, FrameRate rate);

private:
    // The next boundary after `_due`, and its fraction of a nanosecond,
    // in the rate's numerators.
    uint64_t next(FrameRate rate, uint64_t *fraction) const;
    static bool paced(FrameRate rate);

    uint64_t _due = 0;      // the boundary the last frame kept to
    uint64_t _fraction = 0; // of a nanosecond past it, in 1/numerator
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
