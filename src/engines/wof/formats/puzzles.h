// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/wof/formats/program.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::wof {

/** A puzzle as it stands on the board. */
struct Puzzle {
    int category = 0;                         // in Program::categories
    std::array<std::string, kBoardRows> rows; // kBoardColumns each: capital letters, spaces, - and '
};

/** ANSWERS.DAT: the puzzles, and which have been played (docs/engines/wof/formats/answers.md). */
class Puzzles {
public:
    /** The puzzles played in one game: a round's each, and the bonus round's. */
    static constexpr int kInGame = kRounds + 1;

    /** Takes the file's bytes. @return An error if it doesn't hold what it says it does. */
    Error parse(std::vector<uint8_t> file);

    /** How many puzzles there are, and how many games they're for. */
    ///@{
    int count() const { return _count; }
    int games() const { return _count / kInGame; }
    ///@}
    /**
     * Reads a puzzle, from 0 to count() - 1.
     * @param keys Program::rowKeys.
     * @return False if it's damaged.
     */
    bool read(int index, const std::array<uint8_t, kBoardRows> &keys, Puzzle &out) const;
    /** The first puzzle read() refuses; -1 when they're all whole. */
    int firstDamaged(const std::array<uint8_t, kBoardRows> &keys) const;

    /** Whether a game's puzzles, from 0 to games() - 1, are marked as played. */
    ///@{
    bool used(int game) const;
    void setUsed(int game, bool used);
    ///@}
    /**
     * The marks alone: the file's first bytes, which are how many puzzles there are and a bit for each game.
     * takeMarks() sets them again; those of a file with another number of puzzles are left alone.
     * @return An error if they aren't whole.
     */
    ///@{
    std::vector<uint8_t> marks() const;
    Error takeMarks(std::span<const uint8_t> marks);
    ///@}
    /** The file, with the marks as they are now. */
    const std::vector<uint8_t> &bytes() const { return _bytes; }

private:
    std::vector<uint8_t> _bytes;
    int _count = 0;
};

} // namespace reluva::wof
