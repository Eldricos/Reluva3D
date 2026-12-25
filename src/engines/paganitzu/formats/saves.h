// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/paganitzu/formats/rooms.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/**
 * What's known of a saved game, the game's variables as they were
 * (docs/engines/paganitzu/formats/saves.md).
 */
struct SavedGame {
    int roomNumber = 0;
    int player = 0; ///< Al's cell, 0-191.
    int exit = 0;   ///< The exit's.
    int score = 0;
    Room room{}; ///< As it was left.
};

/** Fails unless the file is a saved game of Part `part` (1-3). */
Error readSavedGame(std::span<const uint8_t> file, int part, SavedGame &out);

/** One line of the table of high scores. */
struct HighScore {
    std::string name;
    int score = 0;

    bool operator==(const HighScore &) const = default;
};

using HighScores = std::array<HighScore, 5>;

/** A part's table, best first; fails unless it's whole. */
Error readHighScores(std::span<const uint8_t> file, HighScores &out);
/** The same table as the original writes it. */
std::vector<uint8_t> writeHighScores(const HighScores &scores);

} // namespace reluva::paganitzu
