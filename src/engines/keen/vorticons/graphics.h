// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's tiles, pictures and sprites (EGAHEAD, EGALATCH and
// EGASPRIT). See docs/engines/keen/formats/vorticons-graphics.md.

#include "common/types.h"
#include "engines/keen/picture.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

/** A picture shown whole: the title, "Game Over", and the like. */
struct NamedPicture {
    std::string name; ///< Its artist's name for it, which isn't shown.
    Picture picture;
};

/** One picture of something that moves. */
struct Sprite {
    std::string name;
    Picture picture;
    // The part of it that touches things, in pixels from its top left.
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

/** All of an episode's. */
struct Graphics {
    std::vector<Picture> glyphs; ///< 8x8: letters by their code, and parts of windows.
    std::vector<Picture> tiles;  ///< 16x16.
    std::vector<NamedPicture> pictures;
    std::vector<Sprite> sprites;
};

/** Reads the three files. */
Error readGraphics(std::span<const uint8_t> head, std::span<const uint8_t> latch, std::span<const uint8_t> sprit,
                   Graphics &out);

} // namespace reluva::keen::vorticons
