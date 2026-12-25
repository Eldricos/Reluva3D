// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The games' pictures, of whichever kind, as pixels.

#include "graphics/ega.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen {

/**
 * In a pixel, that what's under it shows. Its colour is then ORed onto
 * that, as the games draw it: 0 in all but some 60 pixels of episode 2's.
 */
constexpr uint8_t kClear = 0x10;

/** A picture: a byte for each pixel, an EGA colour with kClear or without. */
struct Picture {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;

    /** The pixel at (x, y), not checked against the size. */
    uint8_t at(int x, int y) const { return pixels[size_t(y) * size_t(width) + size_t(x)]; }
};

/** Which of a picture's planes says where it's see-through. */
enum class Mask { kNone, kFirst, kLast };

/**
 * A picture stored in planes.
 * @param stride From one plane's start to the next's, in bytes.
 * @return One without pixels if `data` is too short.
 */
Picture readPicture(std::span<const uint8_t> data, size_t stride, int widthBytes, int height, Mask mask);

/** A picture in the standard colours, see-through where it's kClear. */
image::Image toImage(const Picture &picture);

} // namespace reluva::keen
