// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Wheel of Fortune 2003's puzzles (Regular.bin, Bonus.bin). See
// docs/engines/artech/games/wof2003/formats/puzzles.md.

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::artech {

/** One puzzle, as the board shows it. */
struct Puzzle {
    // The board's four rows, 12, 14, 14 and 12 cells long, a space for a
    // cell left blank.
    std::array<std::string, 4> rows;
    uint8_t category = 0; // into puzzleCategoryName
    // The Bonus Question's answers to choose from, when it has one (the
    // file names them "A/B/C"), and which is right; -1 if none is marked.
    std::vector<std::string> choices;
    int answer = -1;

    /** The solution as a line: its rows' words, one space between. */
    std::string solution() const;
};

/** The category's name as the board shows it ("Phrase", "Before & after", ...), or "?" past the table. */
const char *puzzleCategoryName(uint8_t category);

/** Reads a puzzle file, replacing what `out` held. */
Error parsePuzzles(const std::vector<uint8_t> &data, std::vector<Puzzle> &out);

} // namespace reluva::artech
