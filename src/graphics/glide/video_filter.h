// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/glide/pipeline.h"

#include <cstdint>

namespace reluva::glide {

/**
 * How far a neighbour's channel may be from the pixel's, in 8-bit levels,
 * and still be filtered with it (vidMaxRgbDelta, 1 to 63). What Glide
 * programs isn't documented: two steps of a 5-bit channel, so the
 * dither's one-step differences are smoothed and an edge isn't (guessed).
 */
inline constexpr int kVideoFilterDelta = 16;

/**
 * The video output's filter: the 5:6:5 frame to 8 bits a channel, as the
 * Banshee's and Voodoo3's vidProcCfg filter mode 1 names it, "2x2 dither
 * subtract followed by 2x2 box filter" (their specifications). Each
 * pixel has the dither it was drawn with (`ditherMode`, grDitherMode's)
 * taken back out, then is averaged with its right, lower and lower-right
 * neighbours. A neighbour's channel more than `maxDelta` from the pixel's
 * is replaced by the pixel's (vidMaxRgbDelta), so an edge stays sharp.
 * The last column and row are point sampled, as the specifications say
 * of the source's edges. The result goes through `gamma`.
 */
void videoFilter(const uint16_t *pixels, int width, int height, int ditherMode, int maxDelta,
                 const Pipeline::GammaTables &gamma, Surface &out);

} // namespace reluva::glide
