// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Pictures as an EGA card's 16-colour modes keep them, a bit of each pixel
// in each of four planes, and its colours. See docs/common/graphics/ega.md.

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::ega {

/** How many colours a picture can have. */
constexpr int kColors = 16;
/** How many planes hold them. */
constexpr int kPlanes = 4;

/** The colours a picture's pixels stand for, until a program changes the palette. */
const std::array<Color, kColors> &standardColors();

/**
 * What a value in one of the card's 16 palette registers looks like in the
 * 200-line modes: bits 0 to 2 are blue, green and red, bit 4 makes them
 * bright, and the others do nothing.
 */
Color registerColor(uint8_t value);

/**
 * Pixels put together from planes, one after another in `data`: a pixel's
 * bit 0 is from the first plane, and a byte's top bit is its leftmost
 * pixel.
 * @param stride From one plane's start to the next's, in bytes.
 * @param bytes  How much of each plane to read: a pixel for each bit.
 * @param planes At most 8: more than kPlanes for a picture with a mask.
 * @return `bytes` * 8 pixels; none if `data` is too short.
 */
std::vector<uint8_t> readPlanes(std::span<const uint8_t> data, size_t stride, size_t bytes, int planes = kPlanes);

} // namespace reluva::ega
