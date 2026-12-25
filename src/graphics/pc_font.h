// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An 8x8 font in the style of the IBM PC's own, for games that write with
// the letters in its ROM (docs/common/graphics/pc-font.md). Reluva's own,
// drawn for it.

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace reluva::pc_font {

/** A character's width and height, and the step to the next, in pixels. */
constexpr int kSize = 8;

/** A character's rows from the top, the leftmost pixel in the highest bit. */
using Glyph = std::array<uint8_t, kSize>;

/** A character's picture: printable ASCII; any other is blank. */
const Glyph &glyph(char c);

/**
 * Writes in a colour of a kCLUT8 surface (nothing into another), leaving
 * what's between the strokes; clipped to it.
 * @param x,y The first character's top left.
 */
void draw(Surface &surface, int x, int y, std::string_view text, uint8_t color);

} // namespace reluva::pc_font
