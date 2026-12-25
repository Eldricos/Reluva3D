// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game draws on: docs/engines/testdrive/formats/pes.md, Ways of
// drawing.

#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/formats/program.h"
#include "graphics/draw.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::testdrive {

/**
 * A picture of colours 0 to 15, whose four bits are the EGA's planes, that
 * shapes are drawn on. Nothing is drawn outside its window.
 */
class Canvas {
public:
    /** Black. `planes` are the bits its colours can have; what else is drawn is lost. */
    Canvas(int width, int height, uint8_t planes = 15);

    int width() const { return _width; }
    int height() const { return _height; }
    /** Row by row from the top. */
    const std::vector<uint8_t> &pixels() const { return _pixels; }

    /** Where it can be drawn on; all of it at first. */
    ///@{
    void setWindow(const Rect &window);
    void openWindow() { setWindow({0, 0, _width, _height}); }
    const Rect &window() const { return _window; }
    ///@}

    /** Every pixel of the window, or of a part of it. */
    ///@{
    void fill(uint8_t color) { fill(_window, color); }
    void fill(const Rect &part, uint8_t color);
    ///@}
    /** Black, all of it, whatever the window. */
    void clear() { std::ranges::fill(_pixels, uint8_t(0)); }
    /** A line of a pixel around a part of the window. */
    void drawFrame(const Rect &part, uint8_t color);
    /** Colours the pixels of a part of the window 15 less what they were, so that a second time undoes it. */
    void invert(const Rect &part);
    /** Adds a colour's bits to `count` pixels of a row from `x`, which can be before its start: that's the row above. */
    void addRun(int x, int y, int count, uint8_t color);

    /** What a shape's pixel does to the one it's drawn over. */
    enum class Way : uint8_t {
        kCopy,
        kAnd, ///< Keeps what was there where the shape is 15, as an outline is.
        kOr,
        kXor ///< Drawn twice, it's gone again.
    };
    /**
     * With its hot spot at `at`. One that the window's left edge cuts is
     * drawn as wrongly as the original does (0x5d95): not at all if less
     * than 8 pixels of it are left, past the window's right edge, and up to
     * 3 pixels from a multiple of 8, with its first 8 pixels muddled unless
     * it's copied.
     */
    void draw(const Shape &shape, Point at, Way way);
    /** The same with its top left at `corner`. */
    void drawFrom(const Shape &shape, Point corner, Way way);
    /** At the shape's own place, whose lowest two bits don't count (0x6d3c). */
    void drawInPlace(const Shape &shape, Way way);
    /** An outline and then what goes into it. */
    ///@{
    void draw(const Shape &outline, const Shape &shape, Point at);
    void drawInPlace(const Shape &outline, const Shape &shape);
    ///@}
    /** Another canvas with its top left at `at`, as a shape. The planes that one lacks stay as they are. */
    void copy(const Canvas &from, Point at);
    /** One of the 8 steps, from 0, in which another canvas of this size takes this one's place, pixel by pixel. */
    void dissolveTo(const Canvas &to, int step);
    /** Moves the rows from `top` up to `bottom` by one, up or down. The one they move away from stays as it was. */
    ///@{
    void moveUp(int top, int bottom);
    void moveDown(int top, int bottom);
    ///@}
    /** A row of another canvas of this width. */
    void copyRow(const Canvas &from, int fromY, int y);
    /** Adds a line, in colour 15. */
    void drawLine(const Line &line);
    /**
     * Letters of 8 by 8 pixels in a row, on a ground of their own. They
     * start at a multiple of 8, or the one before, and the window doesn't
     * cut them.
     */
    void drawText(const Program &program, std::string_view text, Point at, uint8_t color, uint8_t ground);
    /** The same in the middle of a row. */
    void drawCentred(const Program &program, std::string_view text, int y, uint8_t color, uint8_t ground);

private:
    void drawCut(const std::vector<uint8_t> &pixels, int width, Point corner, Way way, uint8_t planes = 15);
    void drawAt(const std::vector<uint8_t> &pixels, int width, Point corner, Way way, const Rect &window,
                uint8_t planes = 15);

    int _width;
    int _height;
    uint8_t _planes;
    Rect _window;
    std::vector<uint8_t> _pixels;
};

} // namespace reluva::testdrive
