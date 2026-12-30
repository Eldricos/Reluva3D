// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A `.mgp` picture: 16-bit pixels, packed by the game's own compression
 * (docs/engines/surfacethunder/formats/mgp.md).
 */
struct Picture {
    int w = 0;
    int h = 0;
    uint32_t flags = 0;           ///< as stored; 0x20000 with an alpha plane
    uint16_t colorKey = 0;        ///< the pixel value the header names, 0x7c1f (magenta) in every file
    std::vector<uint16_t> pixels; ///< w * h, RGB555, top row first
    std::vector<uint8_t> alpha;   ///< w * h, 255 opaque; empty without an alpha plane
};

/**
 * Reads the picture whose `lz77` header starts at `at` in `bytes`; `at` is
 * moved past its data, where the next one in an `.m2d` starts. Fails on a
 * kind of picture not seen (8-bit, or other than 2 bytes a pixel) or data
 * cut short.
 */
Error parsePicture(const std::vector<uint8_t> &bytes, size_t &at, Picture &out);

/** A `.mgp` file: one picture at its start. */
Error parsePicture(const std::vector<uint8_t> &bytes, Picture &out);

/** The picture as RGBA: RGB555 scaled to eight bits a channel, the alpha plane's or opaque. */
image::Image pictureToImage(const Picture &pic);

} // namespace reluva::surfacethunder
