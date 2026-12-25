// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The score table (SCORES): docs/engines/testdrive/formats/scores.md.

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** One line of the table. */
struct Score {
    std::string driver;
    std::string car; ///< As CARS.TXT has it.
    int32_t points = 0;
};

/** The scores in the table, eight at most, best first; those whose checksum is wrong are left out, as the game does. */
std::vector<Score> readScores(std::span<const uint8_t> file);

/** The checksum of the score of that place in the table, counted from 0, which `line` holds without its end. */
uint8_t scoreChecksum(const std::string &line, size_t place);

} // namespace reluva::testdrive
