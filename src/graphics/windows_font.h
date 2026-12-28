// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

struct Point;

/**
 * One of Windows' own bitmap or vector fonts, at one size, as FNT files and
 * the font resources of FON files hold them
 * (docs/common/graphics/windows-fonts.md). Text is in the font's character
 * set, a byte a character: Windows-1252 for most.
 */
class WindowsFont {
public:
    /** Reads an FNT file or font resource; fails if it isn't one, or is cut short. */
    Error load(std::span<const uint8_t> data);

    /** What the font says of itself; sizes in pixels, or a vector font's own units. */
    struct Metrics {
        std::string face;
        int points = 0;
        int height = 0;
        int ascent = 0;          // from the top to the baseline
        int internalLeading = 0; // the part of the height kept for accents
        int externalLeading = 0; // to be added between lines
        int averageWidth = 0;
        int maxWidth = 0;
        int weight = 400;
        bool italic = false;
        bool underline = false;
        bool strikeOut = false;
        uint8_t charset = 0; // 0 ANSI, 2 symbols, 255 OEM
        uint8_t pitchAndFamily = 0;
        uint8_t firstChar = 0;
        uint8_t lastChar = 0;
        uint8_t defaultChar = 0; // drawn for those the font lacks
        uint8_t breakChar = 0;
    };
    /** The font's metrics. */
    const Metrics &metrics() const { return _metrics; }
    /** Whether its characters are lines, to be scaled, not pictures. */
    bool isVector() const { return _vector; }

    /** How far a character, or a text, advances. */
    ///@{
    int width(uint8_t character) const;
    int width(std::string_view text) const;
    ///@}
    /** Whether a bitmap font's character has the pixel at (x, y) of its cell. */
    bool pixel(uint8_t character, int x, int y) const;
    /** A vector font's character as lines, each its points in turn, from its cell's top left. */
    std::vector<std::vector<Point>> strokes(uint8_t character) const;

    /**
     * Draws the text with its top left at (x, y), clipped to the surface.
     * The colour is for an RGBA32 surface, the index for a CLUT8 one.
     * @param height The height to scale a vector font to; 0 for its own. Bitmap fonts aren't scaled.
     * @return The x after it.
     */
    ///@{
    int draw(Surface &surface, int x, int y, std::string_view text, Color color, int height = 0) const;
    int draw(Surface &surface, int x, int y, std::string_view text, uint8_t index, int height = 0) const;
    ///@}

private:
    struct Glyph {
        int width = 0;
        size_t offset = 0;
        size_t size = 0; // a vector one's strokes, in bytes
    };
    const Glyph &glyph(uint8_t character) const;
    template<typename Plot>
    int drawWith(const Surface &surface, int x, int y, std::string_view text, int height, const Plot &plot) const;

    Metrics _metrics;
    bool _vector = false;
    bool _wide = false; // a vector font's coordinates are two bytes each
    std::vector<uint8_t> _data;
    std::vector<Glyph> _glyphs; // from the first character on
};

/** Every font in a FON file (an NE library of fonts), or the one in an FNT file. */
Error readWindowsFonts(const std::vector<uint8_t> &file, std::vector<WindowsFont> &out);

} // namespace reluva
