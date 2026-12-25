// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC's clock, which ticks each time its timer, at 1,193,182 Hz, has
// counted 65,536: 18.2 times a second.

#pragma once

#include <cstdint>

namespace reluva::noid {

constexpr int64_t kTimerHz = 1193182;
constexpr int64_t kMicrosTimesCount = 65536 * int64_t(1000000);

/** How many ticks there have been by then, in microseconds. */
constexpr int64_t ticksBy(int64_t micros) {
    return micros * kTimerHz / kMicrosTimesCount;
}

/** When that tick comes, in microseconds, rounded up. */
constexpr int64_t timeOfTick(int64_t tick) {
    return (tick * kMicrosTimesCount + kTimerHz - 1) / kTimerHz;
}

} // namespace reluva::noid
