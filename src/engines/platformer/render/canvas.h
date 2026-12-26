// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <string_view>

/**
 * Drawing into an RGBA32 surface, everything clipped to it: what the game's
 * screens and the level editor are made of.
 */
namespace reluva::platformer::canvas {

/** A rectangle filled with a colour. */
void fill(Surface &s, int x, int y, int w, int h, Color c);
/** The same, the colour mixed over what's there: `alpha` 0 to 255. */
void shade(Surface &s, int x, int y, int w, int h, Color c, int alpha);
/** A rectangle's outline, a pixel wide. */
void frame(Surface &s, int x, int y, int w, int h, Color c);
/** A line from one point to another, a pixel wide. */
void line(Surface &s, int x0, int y0, int x1, int y1, Color c);
/**
 * Part of a picture, its see-through pixels left out, at (x, y).
 * @param flip Mirrored left to right.
 * @param scale Each pixel this many square.
 * @param shrink With a scale of 1, a pixel of each this many square drawn,
 *        so that the picture is this many times smaller.
 * @param recolor Each pixel's colour turned to another; null for none.
 */
void picture(Surface &s, const image::Image &img, int sx, int sy, int w, int h, int x, int y, bool flip = false,
             int scale = 1, int shrink = 1, Color (*recolor)(Color) = nullptr);
/**
 * The same, but only some of its pixels, in an even pattern of each 2 x 2:
 * `shown` of the 4, 0 to 4, for a picture fading out.
 */
void faded(Surface &s, const image::Image &img, int sx, int sy, int w, int h, int x, int y, int shown);
/** Text in the built-in font, its top left at (x, y). @return The x after it. */
int text(Surface &s, int x, int y, std::string_view utf8, Color c, int scale = 1);
/** Text with a dark shadow a pixel down and right, to read over anything. */
int shadowText(Surface &s, int x, int y, std::string_view utf8, Color c, int scale = 1);
/** How wide text is in the built-in font. */
int textWidth(std::string_view utf8, int scale = 1);
/** A raised box, as the game's windows have. */
void panel(Surface &s, int x, int y, int w, int h);

} // namespace reluva::platformer::canvas
