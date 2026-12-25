// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/formats/pictures.h"
#include "graphics/draw.h"

#include <cstdint>
#include <string_view>
#include <vector>

// The game's screen and what it draws there: pictures anywhere, everything
// else in cells of a letter's size
// (docs/engines/cluemd/systems/interface.md).

namespace reluva::cluemd {

/** The screen's size in cells. */
///@{
constexpr int kColumns = kScreenW / kLetterSize;
constexpr int kRows = kScreenH / kLetterSize;
///@}

/** A rectangle of cells: left and top inside, right and bottom outside. */
struct Cells : Rect {
    using Rect::Rect;
    /** The pixels it covers. */
    Rect pixels() const { return {left * kLetterSize, top * kLetterSize, right * kLetterSize, bottom * kLetterSize}; }
};

/** The frames in CHARSET, each its eight pieces. */
enum class Frame : uint8_t { kWindow = 0, kButton = 2 };

/** The screen, before the pointer goes over it. */
class Canvas {
public:
    /** `font` is readFont's, and has to outlive it. */
    Canvas(const std::vector<Surface> &font, Display display);

    /** Colour numbers, for palette() of its display. */
    const Surface &surface() const { return _surface; }

    /** Makes it black: all of it, or some cells. */
    ///@{
    void clear();
    void clear(const Cells &cells);
    ///@}

    /**
     * Lines and frames have EGA's colour numbers: on CGA they're drawn in
     * what the CGA program has instead.
     */
    ///@{
    /** Writes a line, each letter's cell black behind it; what goes off the screen is left out. */
    void write(int column, int row, uint8_t colour, std::string_view text);
    /** Draws a frame round the cells, just outside them. */
    void frame(const Cells &inside, Frame frame, uint8_t colour);
    ///@}
    /** Turns every colour there into its opposite. */
    void invert(const Cells &cells);
    /** Draws a picture with its top left at (x, y). */
    void picture(const Surface &picture, int x, int y);
    /** Draws one over what's there: its kSeeThrough pixels are left out. */
    void overlay(const Surface &picture, int x, int y);

private:
    void glyph(int column, int row, uint8_t colour, uint8_t c);

    const std::vector<Surface> &_font;
    const Display _display;
    Surface _surface;
};

} // namespace reluva::cluemd
