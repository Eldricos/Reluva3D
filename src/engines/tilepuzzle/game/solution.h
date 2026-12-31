// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/tiles.h"
#include "engines/tilepuzzle/game/world.h"

#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** The longest game that can be kept or played again: ten hours. */
constexpr int kLongestGame = 10 * 3600 * kTicksPerSecond;

/**
 * What was held on each tick of a game, written as runs: a letter (U, R, D
 * or L, or W for nothing) and for how many ticks, "R30W5U10".
 */
class Recording {
public:
    /** Adds a tick. */
    void add(Direction held);
    /** The recording as text. */
    std::string text() const;
    /** Reads one back; an error if it isn't one, or is longer than kLongestGame. */
    static Error parse(const std::string &text, Recording &out);

    /** A direction held for so many ticks. */
    struct Run {
        Direction held;
        int ticks;
    };
    /** The runs, in order. */
    const std::vector<Run> &runs() const { return _runs; }
    /** How long it is. */
    int ticks() const;
    /** Leaves only its first `ticks`. */
    void cut(int ticks);

    /** A place in it, to read it a tick at a time. */
    struct Place {
        size_t run = 0;
        int ticks = 0; // into that run
    };
    /** The place that many ticks in. */
    Place placeOf(int ticks) const;
    /** What's held at a place, which goes on to the next tick; past the end, nothing. */
    Direction next(Place &at) const;

private:
    std::vector<Run> _runs;
};

/** Whether a recording beats a level, how long it takes, and in how many moves (World::moves). */
struct Proof {
    bool solved = false;
    int ticks = 0;
    int moves = 0;
    int treasures = 0; // found on the way
};
/** How long a game goes on once its recording has ended: its last move may still be under way, or ice carrying the player. */
constexpr int kTicksAfter = 10 * kTicksPerSecond;
/** Plays a recording through on a level, to the end and kTicksAfter on. */
Proof proveRun(const Level &level, const std::string &run);
/** The same with the level's own solution. */
Proof prove(const Level &level);

} // namespace reluva::tilepuzzle
