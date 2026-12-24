// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/draw.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::ttf {

class Hinter;

/**
 * A TrueType font (a game's own .ttf), drawn anti-aliased into RGBA32
 * surfaces. Uses stb_truetype (third_party/stb) for the outlines and their
 * coverage; a font with hinting programs is fitted to the pixel grid by
 * them first, at a whole number of pixels to the em, as Windows draws it
 * (truetype_hinting.h). Glyphs are rendered once per size and kept.
 *
 * Sizes (`pixels`) are in pixels from the top of the tallest letters to the
 * bottom of the lowest (the font's ascent minus its descent).
 */
class Font {
public:
    /** No font until load(). */
    Font();
    ~Font();
    Font(const Font &) = delete;
    Font &operator=(const Font &) = delete;

    /** Takes the font file (the first font of a collection); fails if it isn't TrueType. */
    Error load(std::vector<uint8_t> data);
    /** Whether a font was loaded. */
    bool loaded() const { return !_data.empty(); }
    /** Its family's name, as Windows lists it ('name' table, ID 1); empty if it has none. */
    const std::string &family() const { return _family; }
    /** Whether it's a bold face (OS/2's weight class 600 or more). */
    bool bold() const { return _weightClass >= 600; }

    /** The font as Windows' GDI makes it for a height, in pixels (see cellMetrics()). */
    struct CellMetrics {
        int ppem = 0;    // pixels to the em
        int ascent = 0;  // from the cell's top to the baseline
        int descent = 0; // from the baseline to the cell's bottom
        int externalLeading = 0;
        int averageWidth = 0; // OS/2's average advance, scaled
        int maxWidth = 0;     // the widest advance, scaled
    };
    /**
     * The size GDI gives a font of `height`, as CreateFont takes it: when
     * negative, an em of -height pixels; when positive, the largest em
     * whose cell is no taller. The cell is the VDMX table's extent for the
     * size, or where the font has none, how far its Latin-1 glyphs reach
     * hinted in black and white, which is what VDMX records.
     */
    CellMetrics cellMetrics(int height);
    /** The size, as draw() and width() take it, of an em of `ppem` pixels. */
    float emPixels(int ppem) const;
    /**
     * Smoothed text (the default), or black and white: a pixel set where
     * its centre is inside the outline, as Windows draws text on a
     * 256-colour screen.
     */
    void setSmoothing(bool on);
    /** How far a character moves the pen, rounded to whole pixels as GDI keeps it. */
    int advance(uint32_t codepoint, float pixels);

    /** From one line to the next, the font's line gap included: whole pixels, rounded up. */
    int lineHeight(float pixels) const;
    /**
     * The size of a font of `points`, as Windows makes it at 96 pixels an
     * inch: an em of points x 96 / 72 pixels. `points` itself before a font
     * is loaded.
     */
    float sizeForPoints(float points) const;
    /** From the top of a line to its baseline, in whole pixels. */
    int ascent(float pixels) const;
    /** How far the text advances, in whole pixels rounded up. */
    int width(std::string_view utf8, float pixels);

    /**
     * Draws UTF-8 text with the top of its line at (x, y), clipped to the
     * surface, blended by its coverage times `alpha` (the surface's alpha
     * raised as it is, so it can be an overlay). Nothing on a surface
     * that isn't RGBA32.
     * @return The x after it.
     */
    int draw(Surface &dst, int x, int y, std::string_view utf8, float pixels, Color color, uint8_t alpha = 255);
    /** The same, drawing only within `clip`. */
    int draw(Surface &dst, int x, int y, std::string_view utf8, float pixels, Color color, uint8_t alpha, Rect clip);

    /**
     * The text broken into lines no wider than `maxWidth`, at spaces where
     * it can be (a word too long for a line is left whole), and at line
     * ends.
     */
    std::vector<std::string> wrap(std::string_view utf8, float pixels, int maxWidth);

private:
    struct Glyph {
        int width = 0;
        int height = 0;
        int xoff = 0;
        int yoff = 0;
        float advance = 0;
        std::vector<uint8_t> coverage;
    };
    const Glyph &glyph(uint32_t codepoint, float pixels);
    void render(uint32_t codepoint, float pixels, Glyph &out);
    // How far above and below the baseline the Latin-1 glyphs reach at an
    // em of `ppem` pixels, in black and white.
    std::pair<int, int> inkExtent(int ppem);
    // The glyph hinted, if the hinter can: false to draw it as scaled.
    bool hintedGlyph(uint32_t codepoint, float pixels, Glyph &out);
    float scale(float pixels) const;
    // In black and white: the outline (stb_truetype's vertices, scaled by
    // `s` to pixels, y up) set where pixels' centres are inside it.
    static void fillCentres(const void *vertices, int count, float s, Glyph &g);
    void readWindowsMetrics();

    std::vector<uint8_t> _data;
    struct Info;
    std::unique_ptr<Info> _info;
    std::unique_ptr<Hinter> _hinter; // null: the font isn't hinted
    int _ascent = 0;
    int _descent = 0;
    int _lineGap = 0;
    bool _smooth = true;
    std::string _family;
    int _unitsPerEm = 2048;
    int _weightClass = 400;
    int _winAscent = 0;
    int _winDescent = 0;
    int _averageWidth = 0;
    int _maxAdvance = 0;
    // VDMX's records for a 1:1 screen: by pixels to the em, the extent's
    // top and bottom (y up).
    std::map<int, std::pair<int, int>> _vdmx;
    std::map<int, std::pair<int, int>> _inkExtents;    // inkExtent()'s, by pixels to the em
    std::map<std::pair<uint32_t, int>, Glyph> _glyphs; // (code point, size in 1/16 pixel)
};

} // namespace reluva::ttf
