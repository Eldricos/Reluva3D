// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The scripts' puzzles: steps, each a variable, done in order or in any
// order, and a status variable counting how often all were done. See
// docs/engines/phoenixvr/games/shmummy/systems/puzzles.md.

#include "engines/phoenixvr/formats/save.h"

#include <optional>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

class Interpreter;

/** The puzzles a level's script has made (`Create_Puzzle`, 0x42ff40). */
class Puzzles {
public:
    /** How a puzzle's steps are to be done: its mode. */
    static constexpr int kAnyOrder = 0;
    static constexpr int kInOrder = 1;

    /**
     * `Create_Puzzle(status, mode, steps...)`: a puzzle named by its status
     * variable, or the one of that name made afresh. No variable is set.
     */
    void create(const std::string &status, int mode, std::vector<std::string> steps);

    /** `Puzzle_Solution(status, values...)`: the values its steps have when done. False if there's no such puzzle. */
    bool setSolution(const std::string &status, const std::vector<int> &values);

    /**
     * `Set_Puzzle` and `Item_Puzzle` (0x430480): a step of the first puzzle
     * that has it set to `value`, or to its value when done if none is
     * given, as the puzzle's mode allows; and if every step is then done,
     * the status set to 1, or one more once it is 1 or over.
     *
     * @return False if no puzzle has the step.
     */
    bool set(Interpreter &in, const std::string &step, std::optional<int> value) const;

    /** Lets every puzzle go, as a level's end does (0x42f9d0). */
    void clear() { _puzzles.clear(); }

    /** The puzzles as a save keeps them, and put back from one. */
    ///@{
    const std::vector<SavedPuzzle> &saved() const { return _puzzles; }
    void restore(std::vector<SavedPuzzle> puzzles) { _puzzles = std::move(puzzles); }
    ///@}

private:
    std::vector<SavedPuzzle> _puzzles;
};

} // namespace reluva::phoenixvr
