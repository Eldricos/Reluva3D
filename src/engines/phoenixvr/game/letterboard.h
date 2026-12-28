// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Level 4's letters puzzle: a sentence spelt with letters put in a board's
// boxes. See docs/engines/phoenixvr/games/shmummy/systems/puzzles.md#the-letters-board.

#include "common/types.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::phoenixvr {

/** The letters' board (game +0x1ec): which letter each box holds, its boxes and the sentence to make. */
class LetterBoard {
public:
    /** Boxes, in six rows of 16 on the 640 x 480 screen. */
    static constexpr int kBoxes = 96;
    /** The letters, A to Z; a box empty is -1. */
    static constexpr int kLetters = 26;

    /** A box's sides, in pixels, its right and bottom ones within it. */
    struct Box {
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;
    };

    /**
     * Reads the boxes (0x48004c) and the English sentence (the first of
     * the table at 0x480038, by the language's number) from game.exe; fails
     * if they aren't there as this release has them.
     */
    Error read(const std::vector<uint8_t> &exe);
    /** Whether read() found the boxes. */
    bool hasBoxes() const { return _read; }

    /** The box under (x, y), or -1 (0x4340e2). */
    int boxAt(int x, int y) const;

    /** Box `n`, from 0. */
    const Box &box(int n) const { return _boxes[size_t(n)]; }

    /** Puts a letter, or -1, in a box. */
    void set(int box, int letter);

    /** The letter in a box, or -1. */
    int at(int box) const { return _cells[size_t(box)]; }

    /** `Exit_Mouse_Clip`: every box emptied (0x4342c0). */
    void clear() { _cells.fill(-1); }

    /** Every box as the sentence has it, its gaps empty (0x434310). */
    bool solved() const { return _read && _cells == _answer; }

private:
    std::array<Box, kBoxes> _boxes{};
    std::array<int, kBoxes> _answer{};
    std::array<int, kBoxes> _cells = filled();
    bool _read = false;

    static std::array<int, kBoxes> filled() {
        std::array<int, kBoxes> cells{};
        cells.fill(-1);
        return cells;
    }
};

} // namespace reluva::phoenixvr
