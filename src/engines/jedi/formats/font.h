// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::jedi {

/** A set of characters: the game's own (.fnt), or the menus' (FONT). */
struct Font {
    struct Glyph {
        int w = 0;
        /** By rows, top to bottom, Font::height of them; 0 where nothing is drawn. */
        std::vector<uint8_t> pixels;
    };

    int height = 0;
    /** The row its letters stand on, in a FONT; 0 in an .fnt, which doesn't say. */
    int baseline = 0;
    int first = 0; // the first glyph's character
    int gap = 1;   // between two letters
    /** How wide a blank is, and how far one line is from the next: an .fnt's; 0 in a FONT. */
    ///@{
    int blankWidth = 0;
    int lineGap = 0;
    ///@}
    std::vector<Glyph> glyphs;

    /** A character's glyph, or nullptr if the font has none. */
    const Glyph *find(char c) const {
        const int i = int(uint8_t(c)) - first;
        return i >= 0 && size_t(i) < glyphs.size() ? &glyphs[size_t(i)] : nullptr;
    }
    /** How wide a text is, the gaps between its letters among it. */
    int width(std::string_view text) const;
};

/** An .fnt, whose pixels are the palette's colours (docs/engines/jedi/games/darkforces/formats/fnt.md). */
Error parseFont(const std::vector<uint8_t> &data, Font &out);

/** A FONT, whose pixels are only there (1) or not (docs/engines/jedi/games/darkforces/formats/font.md). */
Error parseMenuFont(const std::vector<uint8_t> &data, Font &out);

} // namespace reluva::jedi
