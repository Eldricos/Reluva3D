// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Level 5's picture puzzle, the griddlers: a grid of cells filled or
// marked empty by the clues printed round it. See
// docs/engines/phoenixvr/games/shmummy/systems/puzzles.md#the-griddlers.

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

/** The griddlers (0x48c538): its cells, each one's value before its last change, and the drag. */
class Griddlers {
public:
    static constexpr int kColumns = 29;
    static constexpr int kRows = 31;
    /** A cell's side in pixels, and the grid's top left on the 640 x 480 screen (0x41dc4c). */
    static constexpr int kCell = 10;
    static constexpr int kLeft = 190;
    static constexpr int kTop = 93;
    /** `Griddlers_Click`'s modes: 5 marks a cell empty, 6 fills it, any other empties it; 10 undoes (0x41dbc0). */
    static constexpr int kMark = 5;
    static constexpr int kFill = 6;
    static constexpr int kUndo = 10;

    /** A cell's value. */
    enum : uint8_t {
        kEmpty = 0,
        kMarked = 1,
        kFilled = 2,
    };

    /**
     * The picture to make, `kRows` strings of `kColumns`, '#' a cell
     * filled: game.exe's own (0x47df14), read by readPattern().
     */
    void setPattern(std::vector<std::string> rows) { _pattern = std::move(rows); }
    /** Whether the picture to make has been set. */
    bool hasPattern() const { return _pattern.size() == size_t(kRows); }

    /** Reads the picture from game.exe, its table of row pointers at 0x47df14; fails if it isn't there. */
    Error readPattern(const std::vector<uint8_t> &exe);

    /** `Griddlers_Open` (0x41d560): the cells, their values before and the drag cleared. */
    void open();

    /**
     * A press of `Griddlers_Click(mode)` with the pointer at (x, y) on the
     * screen, or, with `start` false, a frame of its drag (0x41dbc0, 0x41df90):
     * the cell under it set, and those along its row or column since the
     * last; with no button held, the drag ended and nothing set.
     *
     * @return Whether a cell changed.
     */
    bool click(int mode, int x, int y, bool held, bool start = true);

    /** Whether a drag goes on, and its mode. */
    ///@{
    bool dragging() const { return _dragMode >= 0; }
    int dragMode() const { return _dragMode; }
    ///@}

    /** Whether every cell of the picture is filled and every other marked empty (0x41dd4e). */
    bool solved() const;

    /**
     * `Griddlers_Cheat` (0x41de70): each cell set right when `random()`,
     * taken as `rand()`, gives over 60 of 100; not drawn, not checked.
     */
    void cheat(const std::function<int()> &random);

    /** A cell's value. */
    uint8_t cell(int column, int row) const { return _cells[size_t(row * kColumns + column)]; }

    /**
     * The grid's picture (0x41d8f0), 290 x 310: an empty cell clear, a marked
     * one `marked`'s pixels and a filled one `filled`'s. A piece is read as
     * the game reads its 9 x 9 pictures, ten pixels a row, so each cell's
     * last column is the piece's next row's first pixel; past the piece,
     * where the game reads what follows it, Reluva leaves it clear.
     */
    image::Image draw(const image::Image &marked, const image::Image &filled) const;

private:
    void set(int column, int row, int mode, uint8_t value, bool &changed);

    std::vector<std::string> _pattern;
    std::array<uint8_t, kColumns * kRows> _cells{};
    std::array<uint8_t, kColumns * kRows> _before{};
    int _dragMode = -1;
    int _lastColumn = 0;
    int _lastRow = 0;
};

} // namespace reluva::phoenixvr
