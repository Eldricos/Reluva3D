// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/font.h"
#include "engines/carmen/render/canvas.h"
#include "graphics/draw.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::carmen {

/** Where words go in their area, across it or down it. */
enum class Along { kStart, kCenter, kEnd };

/**
 * A text's lines, each no wider than `width` where it can be broken: at
 * '\r', which its line keeps, and at spaces and hyphens. A line that's to
 * start at the left loses the spaces the one before broke at.
 */
std::vector<std::string_view> breakLines(const Font &font, std::string_view text, int width, Along across);

/** How wide a line is, with the space after each letter. */
int lineWidth(const Font &font, std::string_view line);

/** How far one line's top is below the one's before it. */
inline int lineStep(const Font &font) {
    return font.ascent + font.descent + font.lineGap;
}

/** Writes a text in `area`, on as many lines as it takes; what doesn't fit is cut off. */
void write(Canvas &canvas, const Font &font, std::string_view text, const Rect &area, Along across, Along down,
           uint8_t color);

} // namespace reluva::carmen
