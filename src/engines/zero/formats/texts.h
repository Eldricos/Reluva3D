// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/zero/formats/textures.h"
#include "engines/zero/formats/ucfb.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::zero {

/** A "Locl" chunk: the game's texts in a language. */
struct Localization {
    std::string language;
    /** Each text (UTF-8) and its key, hashed. */
    std::vector<std::pair<uint32_t, std::string>> texts;
};

/** Reads a "Locl" chunk. */
Error readLocalization(const UcfbChunk &chunk, Localization &out);

/** A character of a font; distances in pixels. */
struct Glyph {
    uint16_t code = 0; ///< UTF-16.
    uint8_t page = 0;  ///< Which picture it's in.
    uint8_t advance = 0;
    uint8_t left = 0;
    uint8_t right = 0;
    uint8_t top = 0;
    uint8_t bottom = 0;
    /** Where it is in the picture, 0 to 1. */
    ///@{
    float u0 = 0;
    float u1 = 0;
    float v0 = 0;
    float v1 = 0;
    ///@}
};

/** A "font" chunk. */
struct Font {
    std::string name;
    int lineHeight = 0;
    std::vector<Glyph> glyphs;
    std::vector<Texture> pages;

    /** The glyph for a character; null without one. */
    const Glyph *find(uint32_t code) const;
};

/** Reads a "font" chunk. */
Error readFont(const UcfbChunk &chunk, Font &out);

} // namespace reluva::zero
