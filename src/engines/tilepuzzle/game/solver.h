// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/world.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

namespace reluva::tilepuzzle {

/** What a search for a level's solution came to. */
struct SolverResult {
    /** Whether there's a way. */
    enum class Outcome {
        kSolved,
        kUnsolvable, // every way to play was tried
        kUnfinished, // none found so far
    };
    Outcome outcome = Outcome::kUnfinished;
    std::string solution; // a Recording's text, when solved
    size_t states = 0;    // positions looked at
};

/**
 * Searches the ways to play a level, the most promising first, until one
 * beats it: seldom the shortest. For small levels, as the ways soon run into
 * the millions.
 */
class Solver {
public:
    /** A search about to start. */
    explicit Solver(const Level &level);

    /** Tries each move from one more position: some tenths of a millisecond. False once the search is over. */
    bool step();
    /** What it has come to so far. */
    const SolverResult &result() const { return _result; }
    /** The bytes it takes, roughly: they grow with the positions still to be tried from, and the level's size. */
    size_t memory() const;

private:
    // How a position was come to.
    struct Step {
        size_t before; // the step to where it set off from
        Direction held;
        int ticks;
    };
    struct Position {
        World world;
        size_t step;
        int moves;
    };

    void finish();

    std::vector<Step> _steps;
    std::unordered_set<uint64_t> _seen;
    // By how good they look, the best first, and each list the oldest first.
    std::map<int, std::deque<Position>> _open;
    size_t _waiting = 0; // positions in _open
    size_t _worldSize;   // bytes, of a copy of the level
    SolverResult _result;
};

/** Searches until some `maxStates` positions have been looked at. */
SolverResult solve(const Level &level, size_t maxStates);

} // namespace reluva::tilepuzzle
