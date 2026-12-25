// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string_view>

/**
 * Letters for games that wrote with the computer's own, in cells of 8 x 8
 * pixels, as a PC's BIOS has them for its graphics modes
 * (docs/common/graphics/cell-font.md). These were drawn for Reluva.
 */
namespace reluva::cell_font {

/** A cell's width and height in pixels. */
constexpr int kCellSize = 8;

/** A cell's rows from the top, the leftmost pixel the highest bit. */
using Cell = std::array<uint8_t, kCellSize>;

/** A character's cell: ASCII's, 0x1a's arrow to the right, and a hollow box for any other. */
const Cell &cell(uint8_t character);

/**
 * Draws a character's whole cell with its top-left corner at (x, y) on a
 * CLUT8 surface (nothing on another), clipped to it.
 */
void draw(Surface &surface, int x, int y, uint8_t character, uint8_t ink, uint8_t paper);
/** The same for each character of a line of text, a cell apart. */
void draw(Surface &surface, int x, int y, std::string_view text, uint8_t ink, uint8_t paper);

} // namespace reluva::cell_font
