// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/world.h"

#include <string>

namespace reluva::tilepuzzle {

/** Where a recording stops beating its level, for someone who has just changed the level. */
struct Breakage {
    /** What goes wrong there. */
    enum class Kind {
        kNone,      // nothing: it beats the level
        kBlocked,   // the player can't make the move into `cell`
        kExitShut,  // as kBlocked, for want of `gems` or `goals`
        kElsewhere, // the player comes to another cell than before
        kDied,
        kUnfinished, // every move is made, and the exit not reached
    };
    Kind kind = Kind::kNone;
    int ticks = 0; // when: the last tick before it, or the one the player died on
    int move = 0;  // which move that is, from 1
    Cell cell;     // where to look
    int gems = 0;  // still to be found
    int goals = 0; // still without a boulder
    Death death = Death::kNone;
};

/**
 * Plays a recording on a level to find where it goes wrong.
 * @param worked The level as it was when the recording beat it, to tell the
 *        first move that comes out another way. Null if that isn't known:
 *        only how it ends can be told then.
 */
Breakage findBreakage(const Level &level, const std::string &run, const Level *worked);

/** What went wrong, "At move 12 the player can't go on."; empty for kNone. */
std::string breakageText(const Breakage &breakage);

} // namespace reluva::tilepuzzle
