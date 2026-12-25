// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/carmen/formats/font.h"
#include "engines/carmen/formats/picture.h"
#include "graphics/draw.h"

#include <cstdint>

namespace reluva::carmen {

constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 200;
constexpr Rect kWholeScreen{0, 0, kScreenWidth, kScreenHeight};

/**
 * A picture the size of the screen to draw on, in palette indices: the
 * screen's own, or one that's got ready out of sight. Everything is drawn
 * inside the clip, which is all of it at first.
 */
class Canvas {
public:
    /** All of colour 0. */
    Canvas() { draw::create(_surface, kScreenWidth, kScreenHeight); }

    const Surface &surface() const { return _surface; }
    /** The pixel at a place that's on the screen. */
    uint8_t at(int x, int y) const { return *draw::at(_surface, x, y); }

    void setClip(const Rect &area);
    void clearClip() { _clip = kWholeScreen; }

    void dot(int x, int y, uint8_t color) { fill({x, y, x + 1, y + 1}, color); }
    void fill(const Rect &area, uint8_t color);
    /** An outline a pixel wide, just inside `area`. */
    void frame(const Rect &area, uint8_t color);
    /** Combines each pixel with a colour by exclusive or, so that a second time puts it back. */
    void flip(const Rect &area, uint8_t color);

    /** Each with its top left at (x, y). */
    ///@{
    /** Every pixel, those of colour 0 too. */
    void picture(int x, int y, const Picture &picture);
    /** Leaves out the pixels of colour 0. */
    void seeThrough(int x, int y, const Picture &picture);
    /** A shape's, or a letter's, pixels, all in one colour. */
    void shape(int x, int y, const Picture &shape, uint8_t color);
    void letter(int x, int y, const Font::Character &letter, uint8_t color);
    ///@}
    /** A letter by flip(). */
    void flipLetter(int x, int y, const Font::Character &letter, uint8_t color);

    /** Copies `area` of another to the same place here, or so far from it. */
    void copy(const Canvas &from, const Rect &area, Point by = {});

private:
    /** Has `color(column, row)` give each pixel that's inside the clip, or -1 to leave it. */
    template<typename ColorAt>
    void plot(int x, int y, int width, int height, const ColorAt &color);

    Surface _surface;
    Rect _clip = kWholeScreen;
};

} // namespace reluva::carmen
