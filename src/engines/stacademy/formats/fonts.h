// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::stacademy {

/** One character of a font. */
struct Glyph {
    int w = 0;
    int h = 0;                     ///< From the line's bottom up: a small letter's is less than the font's.
    std::vector<uint8_t> coverage; ///< Row by row, 0 (clear) to 255.
};

/** A font of the game's, with a glyph for each byte. */
struct Font {
    int height = 0;     ///< Pixels, of the tallest glyph.
    int spaceWidth = 0; ///< How far a space moves on; 0 where the space is a glyph.
    int gap = 0;        ///< Between glyphs.
    int lineGap = 0;
    std::vector<Glyph> glyphs;
};

/** Reads a smooth-edged font (`.AAF`; docs/engines/stacademy/formats/fonts.md). */
Error readAaf(const uint8_t *data, size_t size, Font &out);
/** Reads a plain font (`.FON`, nothing to do with Windows'). */
Error readFon(const uint8_t *data, size_t size, Font &out);

} // namespace reluva::stacademy
