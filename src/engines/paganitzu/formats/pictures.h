// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::paganitzu {

/** The two kinds of screen the game has pictures for. */
enum class Display {
    kEga, ///< 16 colours: palette indices as kEgaColors has them.
    kCga, ///< 4 colours.
};

/**
 * The pictures in a file of them, as BASIC's GET keeps a piece of the screen
 * (docs/engines/paganitzu/formats/tiles.md): the tiles, the score's digits,
 * and Part 2's few of its own. Fails when one doesn't fit in the file.
 * @param out CLUT8, in the display's colours.
 */
Error readPictures(std::span<const uint8_t> file, Display display, std::vector<Surface> &out);

/** The display's colours, by the pictures' indices: 16 for EGA, and CGA's green, red and brown. */
std::span<const Color> displayColors(Display display);

/** The picture in RGBA, in the display's colours. */
Surface toRgba(const Surface &picture, Display display);

/** The pictures side by side, `across` to a row, each in a cell as large as the largest. */
Surface pictureSheet(const std::vector<Surface> &pictures, int across);

} // namespace reluva::paganitzu
