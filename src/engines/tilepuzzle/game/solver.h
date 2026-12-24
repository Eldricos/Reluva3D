// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"

#include <cstddef>
#include <string>

namespace reluva::tilepuzzle {

/** What a search for a level's solution came to. */
struct SolverResult {
    /** Whether there's a way; kGaveUp: none in the positions it was allowed. */
    enum class Outcome {
        kSolved,
        kUnsolvable, // every way to play was tried
        kGaveUp,     // there were more than `maxStates`
    };
    Outcome outcome = Outcome::kGaveUp;
    std::string solution; // a Recording's text, when solved
    int moves = 0;
    size_t states = 0; // positions looked at
};

/**
 * Searches the ways to play a level, the most promising first, until one
 * beats it: seldom the shortest. For small levels, as the ways soon run into
 * the millions. It takes some 2 KB of memory for each position waiting to be
 * tried.
 */
SolverResult solve(const Level &level, size_t maxStates);

} // namespace reluva::tilepuzzle
