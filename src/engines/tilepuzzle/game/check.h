// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"

#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** Something wrong with a level, as a sentence for the person designing it. */
struct Problem {
    std::string text;
    bool fatal = false;        // it can't be won; else it may be meant
    std::vector<Cell> cells{}; // where, by rows; none if it's about something that isn't there
};

/**
 * What's wrong with a level that can be seen without playing it, the worst
 * first: no exit, too few gems, a door without a key, a gem walled in.
 */
std::vector<Problem> checkLevel(const Level &level);
/**
 * The same for a game's hub, which isn't won, and what's wrong with its
 * doors.
 * @param levels The files of the game's levels.
 * @param chapters How many chapters it has: each works the gates of a colour.
 */
std::vector<Problem> checkHub(const Level &hub, const std::vector<std::string> &levels, size_t chapters);

} // namespace reluva::tilepuzzle
