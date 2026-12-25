// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What takes time on the game's screen, as a list of pictures that each
// stand for some of the timer's ticks.

#include "engines/wof/formats/program.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace reluva::wof {

/** One picture: drawn, then left for a while before the next. */
struct Step {
    std::function<void()> draw;
    int ticks = 0;                              // the timer's, 64 to a second
    std::optional<TuneId> sound = std::nullopt; // starts as it's drawn
};
using Steps = std::vector<Step>;

/** How long after the timer's start its tick `ticks` comes, in milliseconds, rounded up. */
uint64_t ticksToMs(uint64_t ticks);

/** Plays steps by a clock. */
class StepPlayer {
public:
    /** `play` is given each sound as its step comes; none leaves them out. */
    explicit StepPlayer(std::function<void(TuneId)> play = {}) : _play(std::move(play)) {}

    /** Draws the first of `steps`, in place of what was playing. */
    void start(Steps steps, uint64_t nowMs);
    /** Leaves out the steps still to come. */
    void stop() { _steps.clear(); }
    /** Draws the steps whose time has come by `nowMs`. @return Whether there was one. */
    bool update(uint64_t nowMs);
    /** Whether the last step still stands, or some are to come. */
    bool playing() const { return !_steps.empty(); }

private:
    std::function<void(TuneId)> _play;
    Steps _steps;
    size_t _next = 0;
    uint64_t _startMs = 0;
    uint64_t _ticks = 0; // from the start to the next step
};

} // namespace reluva::wof
