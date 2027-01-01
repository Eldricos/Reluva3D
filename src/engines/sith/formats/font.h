// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/sith/formats/bitmap.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::sith {

/**
 * A .sft font: where each character's glyph is in a strip of glyphs side
 * by side, a .bm picture (docs/engines/sith/games/jk/formats/sft.md).
 */
struct Font {
    /** A glyph's place in the strip. */
    struct Glyph {
        int32_t x = 0;
        int32_t width = 0;
    };

    /** Pixels added after each glyph (0x4347d0). */
    int32_t gap = 0;
    /** How far white space moves the text, in pixels (0x43470a). */
    int32_t spaceWidth = 0;
    /** The character drawn for one the font lacks (0x434734). */
    uint16_t fallback = 0;
    /** Each character's glyph, by its code (Windows-1252 in the game's fonts). */
    std::map<uint16_t, Glyph> glyphs;
    /** The strip, in its first cel. */
    Bitmap strip;

    /** A character's glyph, or nullptr if the font hasn't one. */
    const Glyph *glyph(uint16_t code) const {
        auto it = glyphs.find(code);
        return it == glyphs.end() ? nullptr : &it->second;
    }
    /** White space as the game takes it: the C library's (0x512d30, with the space mask). */
    static bool isWhite(char ch);
    /** A character's glyph as the game finds it: its own, else the fallback's; nullptr for white space or neither. */
    const Glyph *drawnGlyph(char ch) const;
};

/** Reads a .sft file; fails if it's not one, or its glyphs fall outside the strip. */
Error parseFont(const std::vector<uint8_t> &data, Font &out);

/** A .sft file of `font`, as parseFont reads it: its characters in ranges of consecutive codes. */
std::vector<uint8_t> writeFont(const Font &font);

/**
 * How wide `text` is in `font`, in the font's pixels, spaced as the game
 * spaces it (docs/engines/sith/games/jk/formats/sft.md): each glyph and the
 * font's gap after it, white space (the C library's, a line break among it)
 * the font's space width, a character the font lacks its fallback's; a tab
 * is taken as a space.
 */
int fontTextWidth(const Font &font, std::string_view text);
/**
 * `text` broken into lines `width` pixels wide in `font`, as the game breaks
 * a subtitle (0x4352c0): word by word, a word with the white space after it;
 * a line ends before a word that would take it to `width` or past, unless
 * it's the line's first. A line keeps the white space it ends with, which
 * counts when it's centred; a line break is white space like any other.
 */
std::vector<std::string> subtitleLines(const Font &font, std::string_view text, int width);

} // namespace reluva::sith
