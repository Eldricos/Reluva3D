// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// IBM's Color Graphics Adapter, for games drawn for its 320x200 mode of
// four colours (docs/common/graphics/cga.md).

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reluva::cga {

/** The 320x200 mode's size, and the shape of the screen it filled. */
///@{
constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr int kShapeWidth = 4;
constexpr int kShapeHeight = 3;
///@}

/** Its 16 colours by number: 1 is blue, 2 green, 4 red, and 8 makes them bright. */
extern const std::array<Color, 16> kColors;

/** The 320x200 mode's three sets of colours 1 to 3, by how they look when dim. */
enum class ColorSet {
    kGreenRedBrown,    // palette 0; yellow for brown when bright
    kCyanMagentaWhite, // palette 1
    kCyanRedWhite,     // the one with the colour signal off (mode 5)
};

/**
 * The four colours pixels of 0 to 3 have.
 * @param background Colour 0, any of the 16.
 */
std::array<Color, 4> palette(ColorSet set, bool bright, int background = 0);

/** The bytes a row of `width` pixels takes. */
constexpr size_t rowBytes(int width) {
    return size_t(width + 3) / 4;
}

/**
 * A picture kept as the card's memory holds pixels, four to a byte, the
 * leftmost in the highest two bits, its rows one after another: made a
 * kCLUT8 surface of 0 to 3.
 * @return False if there are too few bytes, or it has no size; `out` is
 *         then as it was.
 */
bool unpack(std::span<const uint8_t> packed, int width, int height, Surface &out);

} // namespace reluva::cga
