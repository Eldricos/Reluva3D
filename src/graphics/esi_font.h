// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva {

/**
 * A font in an ESI file, as many DOS games of the late 1980s have them
 * (docs/common/graphics/esi-fonts.md): a picture for each ASCII character
 * after the space, in one colour. How far apart they go is the game's
 * affair, as games differ in it.
 */
class EsiFont {
public:
    /** Reads a file; fails if it can't be a font, or is cut short. */
    Error load(std::span<const uint8_t> data);

    /** The characters it has: the first one's code, and how many follow on from it. */
    ///@{
    uint8_t firstChar() const { return _firstChar; }
    int count() const { return static_cast<int>(_widths.size()); }
    ///@}
    /** The rows of a character's picture, and how many are above the line it's drawn at. */
    ///@{
    int height() const { return _height; }
    int ascent() const { return _ascent; }
    ///@}
    /** The columns of a character's picture: at least its width. */
    int pictureWidth() const { return _rowBytes * 8; }
    /** A character's width by the font's table, in pixels; 0 for one it lacks. */
    int width(uint8_t character) const;
    /** Whether a character has the pixel at (x, y) of its picture; false outside it. */
    bool pixel(uint8_t character, int x, int y) const;

    /**
     * Draws a character on a CLUT8 surface, its picture's left at `x` and
     * the line it stands on at `y`, clipped to the surface. Its other
     * pixels are left alone, and so is all for a character the font lacks.
     */
    void draw(Surface &surface, int x, int y, uint8_t character, uint8_t index) const;

private:
    uint8_t _firstChar = 0;
    int _height = 0;
    int _ascent = 0;
    int _rowBytes = 0;
    int _glyphBytes = 0;
    std::vector<uint8_t> _widths;
    std::vector<uint8_t> _bits; // the pictures, one after another
};

} // namespace reluva
