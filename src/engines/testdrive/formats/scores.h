// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The score table (SCORES): docs/engines/testdrive/formats/scores.md.

#include <cstddef>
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

constexpr size_t kMostScores = 8;

/** The scores in the table, best first. Those whose checksum is wrong are left out, as the game does. */
std::vector<Score> readScores(std::span<const uint8_t> file);
/** The table as the game writes it, with nobody and no points where there's no score. */
std::vector<uint8_t> writeScores(const std::vector<Score> &scores);

/** Whether so many points get a place in the table. */
bool isBestScore(const std::vector<Score> &scores, int32_t points);
/** Gives a score its place, after those as good; the last one there's no room for goes. */
void addScore(std::vector<Score> &scores, const Score &score);

/** The checksum of the score of that place in the table, counted from 0, which `line` holds without its end. */
uint8_t scoreChecksum(const std::string &line, size_t place);

} // namespace reluva::testdrive
