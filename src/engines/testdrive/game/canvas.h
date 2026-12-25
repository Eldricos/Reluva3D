// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the game draws on: docs/engines/testdrive/formats/pes.md, Ways of
// drawing.

#include "engines/testdrive/formats/pictures.h"
#include "engines/testdrive/formats/program.h"
#include "graphics/draw.h"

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

    /** Every pixel of the window. */
    void fill(uint8_t color);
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
     * 3 pixels from a multiple of 8, with its first 8 pixels muddled.
     */
    void draw(const Shape &shape, Point at, Way way);
    /** At the shape's own place, whose lowest two bits don't count (0x6d3c). */
    void drawInPlace(const Shape &shape, Way way);
    /** An outline and then what goes into it. */
    ///@{
    void draw(const Shape &outline, const Shape &shape, Point at);
    void drawInPlace(const Shape &outline, const Shape &shape);
    ///@}
    /** Another canvas with its top left at `at`. The planes that one lacks stay as they are. */
    void copy(const Canvas &from, Point at);
    /** Adds a line, in colour 15. */
    void drawLine(const Line &line);
    /** Letters of 8 by 8 pixels in a row, on a ground of their own. */
    void drawText(const Program &program, std::string_view text, Point at, uint8_t color, uint8_t ground);

private:
    void drawAt(const std::vector<uint8_t> &pixels, int width, Point corner, Way way, const Rect &window,
                uint8_t planes = 15);

    int _width;
    int _height;
    uint8_t _planes;
    Rect _window;
    std::vector<uint8_t> _pixels;
};

} // namespace reluva::testdrive
