// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/tiles.h"

#include <string>
#include <vector>

namespace reluva::tilepuzzle {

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
    /** Reads one back; an error if it isn't one, or is longer than an hour. */
    static Error parse(const std::string &text, Recording &out);

    /** A direction held for so many ticks. */
    struct Run {
        Direction held;
        int ticks;
    };
    /** The runs, in order. */
    const std::vector<Run> &runs() const { return _runs; }

private:
    std::vector<Run> _runs;
};

/** Whether a level's solution beats it, and how long it takes. */
struct Proof {
    bool solved = false;
    int ticks = 0;
};
/** Plays a level's solution through, to the end and a few seconds on. */
Proof prove(const Level &level);

} // namespace reluva::tilepuzzle
