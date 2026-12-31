// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/pace.h"

#include "engines/tilepuzzle/game/world.h"

namespace reluva::tilepuzzle {

namespace {

constexpr uint64_t kTick = uint64_t(1000) * 100; // milliseconds in a second, and percent
// After a long wait (a window being dragged), the game doesn't rush to catch up.
constexpr uint64_t kMostTicks = 8;

} // namespace

int Pace::ticks(uint64_t now, int percent) {
    _part += (now - _last) * uint64_t(kTicksPerSecond) * uint64_t(percent);
    _last = now;
    const uint64_t whole = _part / kTick;
    _part %= kTick;
    return int(whole < kMostTicks ? whole : kMostTicks);
}

} // namespace reluva::tilepuzzle
