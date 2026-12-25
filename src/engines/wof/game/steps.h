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
    bool mayEnd = false;                        // whether the steps can be cut short once it's over
};
using Steps = std::vector<Step>;

/** The timer's ticks in some milliseconds, and the first of those that has so many ticks. */
///@{
uint64_t msToTicks(uint64_t ms);
uint64_t ticksToMs(uint64_t ticks);
///@}

/** Plays steps by the timer's ticks. */
class StepPlayer {
public:
    /** `play` is given each sound as its step comes; none leaves them out. */
    explicit StepPlayer(std::function<void(TuneId)> play = {}) : _play(std::move(play)) {}

    /**
     * Starts `steps` at tick `at`, in place of what was playing. Nothing is
     * drawn before update().
     * @param isCut Asked where they can be cut short, if they are to be.
     */
    void start(Steps steps, uint64_t at, std::function<bool()> isCut = {});
    /** Leaves out the steps still to come. */
    void stop() { _steps.clear(); }
    /** Draws the steps whose time has come by tick `now`. */
    void update(uint64_t now);
    /** Whether they were cut short. */
    bool wasCut() const { return _cut; }
    /** Whether the last step still stands, or some are to come. */
    bool playing() const { return !_steps.empty(); }
    /** The tick the last step stood until, once it's no longer playing(). */
    uint64_t end() const { return _at; }

private:
    std::function<void(TuneId)> _play;
    std::function<bool()> _isCut;
    bool _cut = false;
    Steps _steps;
    size_t _next = 0;
    uint64_t _at = 0; // the next step's tick, or the end's
};

} // namespace reluva::wof
