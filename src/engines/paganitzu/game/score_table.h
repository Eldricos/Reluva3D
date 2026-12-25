// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/saves.h"

#include <array>
#include <filesystem>
#include <string>
#include <utility>

namespace reluva::paganitzu {

/**
 * Part 1's five best scores (docs/engines/paganitzu/systems/score-and-lives.md#the-high-scores),
 * in the original's file. Reluva writes it into a folder of its own; what
 * the original left beside its files is read till that folder has one.
 */
class ScoreTable {
public:
    ScoreTable(std::filesystem::path saves, std::filesystem::path game)
        : _saves(std::move(saves)), _game(std::move(game)) {}

    /** Reads the file; without one that can be read, the scores are the original's first, by the players given. */
    void load(const std::array<std::string, 5> &firstPlayers);
    const HighScores &scores() const { return _scores; }
    /** Whether the score is more than the last on the table. */
    bool takes(int score) const { return score > _scores.back().score; }
    /** Puts it on the table, below any equal to it, and writes the file. */
    Error add(const std::string &name, int score);

private:
    std::filesystem::path _saves;
    std::filesystem::path _game;
    HighScores _scores;
};

} // namespace reluva::paganitzu
