// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/keen/picture.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::keen::galaxy {

/**
 * The card's memory as episodes 4 and 5 use it: a tile more each way than
 * the monitor shows, which may start anywhere in the first. Each place is a
 * colour, 0 to 15.
 */
class Page {
public:
    /** What the monitor shows of it. */
    ///@{
    static constexpr int kScreenWidth = 320;
    static constexpr int kScreenHeight = 200;
    ///@}

    /** All of it. */
    ///@{
    static constexpr int kWidth = kScreenWidth + 16;
    static constexpr int kHeight = kScreenHeight + 24;
    ///@}

    Page() : _pixels(size_t(kWidth) * kHeight) {}

    /** Puts a picture at a place, which may be partly or all outside; one with kClear lets what's there through. */
    void draw(const Picture &picture, int x, int y);
    /** Fills a part with a colour. */
    void fill(int x, int y, int width, int height, uint8_t color);
    /** A pixel, for what draws by itself; one outside does nothing. */
    void set(int x, int y, uint8_t color);

    /** Adds a colour's bits to a pixel, or takes those it has: how the games write. One outside does nothing. */
    void flip(int x, int y, uint8_t color);
    /** Copies some of another page to row `toY` of this one, in the same columns. */
    void copy(const Page &from, int x, int y, int width, int height, int toY);

    /** Where the shown part starts. */
    ///@{
    void setPan(int x, int y);
    int panX() const { return _panX; }
    int panY() const { return _panY; }
    ///@}
    /** The shown part's row `y`, kScreenWidth long. */
    const uint8_t *shownRow(int y) const;

private:
    std::vector<uint8_t> _pixels;
    int _panX = 0;
    int _panY = 0;
};

} // namespace reluva::keen::galaxy
