// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::xwing {

/** A font: the front end's `.ABP` or flight's `.FNT` (docs/engines/xwing/games/xwa/formats/fonts.md). */
struct Font {
    struct Glyph {
        int w = 0;
        int h = 0;
        /** How much of each pixel it covers, 0 to 255, row by row. */
        std::vector<uint8_t> coverage;
    };
    /** By character; one the font hasn't is empty. */
    std::array<Glyph, 256> glyphs;
    /** The tallest glyph's height. */
    int height = 0;
};

/** Reads an `.ABP` font, whose glyphs are smoothed; an error if it's damaged. */
Error parseAbp(const std::vector<uint8_t> &data, Font &out);

/** Reads an `.FNT` font, a bit for each pixel; an error if it's damaged. */
Error parseFnt(const std::vector<uint8_t> &data, Font &out);

} // namespace reluva::xwing
