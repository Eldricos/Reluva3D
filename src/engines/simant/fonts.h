// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/bitmap_letters.h"
#include "graphics/text_letters.h"
#include "common/types.h"

#include <cstdint>
#include <memory>
#include <vector>

// SimAnt's own fonts, FONT1 to FONT4 (T50): the Macintosh's bitmap fonts
// as files, read and written again with a translation's letters. See
// docs/engines/simant/systems/translation.md.

namespace reluva::simant {

/** A glyph of a MacFont, as its strike and offset/width tables have it. */
struct MacGlyph {
    bool present = false;        ///< false: the font's missing glyph is drawn
    int offset = 0;              ///< its image's first column from the pen, less the font's kernMax
    int advance = 0;             ///< the pen's move
    int width = 0;               ///< its image's columns
    std::vector<uint8_t> pixels; ///< width × the font's height, rows top first: 1 ink, 0 clear
    bool operator==(const MacGlyph &) const = default;
};

/**
 * A Macintosh bitmap font file as SimAnt has them: its 26-byte header,
 * big-endian, the strike, then the location and offset/width tables, and
 * a height table where its type says (bit 0).
 */
struct MacFont {
    uint16_t type = 0;
    int first = 0;
    int last = 0;
    int widMax = 0; ///< as the file has it, which FONT4's is less than its widest advance
    int kernMax = 0;
    int nDescent = 0;
    int rectWidth = 0; ///< fRectWidth, as the file has it
    int height = 0;    ///< fRectHeight: every glyph's rows
    int ascent = 0;
    int descent = 0;
    int leading = 0;
    uint16_t end = 0xffff;        ///< the offset/width table's last entry, after the missing glyph's
    uint16_t heightsEnd = 0;      ///< the height table's, likewise
    std::vector<MacGlyph> glyphs; ///< first to last, then the missing glyph
    bool operator==(const MacFont &) const = default;
};

Error readMacFont(const std::vector<uint8_t> &bytes, MacFont &out);
std::vector<uint8_t> writeMacFont(const MacFont &font);

/**
 * The font's own letters by code point, its bytes Mac Roman's, and those
 * built of them (BitmapLetters): a glyph is the pen's advance wide, its
 * image where the pen puts it, cut at the glyph's sides.
 */
std::shared_ptr<BitmapLetters> macFontLetters(const MacFont &font);

/**
 * The font with each byte to 255 drawing `text`'s letter for it: the
 * font's own, where it has that letter, as it is; else built or made
 * (TextLetters), its image at the pen; else a copy of the missing
 * glyph, so that no byte is left missing.
 */
MacFont macFontForText(const MacFont &font, const TextLetters &text);

} // namespace reluva::simant
