// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What episodes 1 to 3 draw on. See docs/engines/keen/systems/vorticons-screen.md.

#include "engines/keen/picture.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::keen::vorticons {

/**
 * The card's memory as the games use it: what the monitor shows, and a
 * margin all round for things partly out of it. Each place is a colour, 0
 * to 15.
 */
class Page {
public:
    /** What the monitor shows of it. */
    ///@{
    static constexpr int kScreenWidth = 320;
    static constexpr int kScreenHeight = 200;
    ///@}
    /** How far the first tile is from the left and the top. */
    static constexpr int kMargin = 32;
    /** The same, in drawAt()'s columns. */
    static constexpr int kFirstColumn = kMargin / 8;

    Page() : _pixels(size_t(kWidth) * kHeight) {}

    /** Puts a picture at a place counted from the first tile; one with kClear lets what's there through. */
    void draw(const Picture &picture, int x, int y);
    /** A tile with holes: where `mask` has a bit of a colour set, that bit is kept as it was. */
    void drawMasked(const Picture &picture, const Picture &mask, int x, int y);
    /**
     * The same as draw(), at a place counted as the games' windows do: columns
     * of 8 pixels, 4 of them left of the first tile, and rows from the top of
     * what's shown.
     */
    void drawAt(const Picture &picture, int column, int y);
    /** Moves the rows from `top` to `bottom`, not itself moved, by 8 rows up or down, counted as drawAt() does. */
    void scroll(int top, int bottom, int rows);

    /** How far the shown part is from the first tile: up to 15 pixels each way. */
    void setPan(int x, int y);
    /** The shown part's row `y`, kScreenWidth long. */
    const uint8_t *shownRow(int y) const;

private:
    static constexpr int kWidth = 384;
    static constexpr int kHeight = 320;

    std::vector<uint8_t> _pixels;
    int _panX = 0;
    int _panY = 0;
};

} // namespace reluva::keen::vorticons
