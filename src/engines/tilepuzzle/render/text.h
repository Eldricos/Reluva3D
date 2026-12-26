// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "graphics/draw.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/** Text and panels in palette colours, in Reluva's built-in font (graphics/font.h). */
namespace reluva::tilepuzzle::text {

/** A line's height at scale 1, in pixels. */
constexpr int kLineHeight = 11;

/** The width in pixels. */
int width(std::string_view utf8, int scale = 1);
/** Draws one line with its top left at (x, y). */
void draw(Surface &out, int x, int y, std::string_view utf8, uint8_t color, int scale = 1);
/** The same with its middle at `x`, over a one-pixel shadow. */
void drawCentred(Surface &out, int x, int y, std::string_view utf8, uint8_t color, int scale = 1);
/** The text cut short with ".." if it's wider than `room` pixels. */
std::string fitted(std::string_view utf8, int room);
/** The text in lines of at most `columns` characters, broken at spaces; or where each starts and ends, in bytes. */
///@{
std::vector<std::string> wrapped(std::string_view utf8, int columns);
std::vector<std::pair<size_t, size_t>> wrappedAt(std::string_view utf8, int columns);
///@}

/** How many characters go on a line of message(). */
constexpr int kMessageColumns = 46;
/** A panel with a few lines of text across `area`, at its top or its bottom. */
void message(Surface &out, const Rect &area, bool low, const std::vector<std::string> &lines, uint8_t fill,
             uint8_t edge);

/** A panel: `fill` inside a double line of `edge`. */
void panel(Surface &out, const Rect &r, uint8_t fill, uint8_t edge);

} // namespace reluva::tilepuzzle::text
