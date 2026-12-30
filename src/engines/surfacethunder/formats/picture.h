// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A picture packed by the game's own compression: a `.mgp` file, 16-bit,
 * or a model's texture, 8-bit with a palette
 * (docs/engines/surfacethunder/formats/mgp.md).
 */
struct Picture {
    int w = 0;
    int h = 0;
    int depth = 2;                ///< bytes a pixel: 2, or 1 for an index into `palette`
    uint32_t flags = 0;           ///< as stored; 0x20000 with an alpha plane, 0x8 with a palette
    uint16_t colorKey = 0;        ///< the pixel value the header names: 0x7c1f (magenta) in a `.mgp`, 0 in a texture
    std::vector<uint16_t> pixels; ///< w * h, top row first: RGB555, or the index at a byte a pixel
    std::vector<uint8_t> alpha;   ///< w * h, 255 opaque; empty without an alpha plane
    std::array<Color, 256> palette{}; ///< at a byte a pixel; the entries the file doesn't give are black
};

/**
 * Reads a palette: a header of 8 bytes, its kind (2, three bytes an
 * entry, in every file), the number of entries and the first one's index,
 * then the entries. `len` is what the file gives it.
 */
Error parsePalette(const uint8_t *p, size_t len, std::array<Color, 256> &out);

/**
 * Reads the picture whose `lz77` header starts at `at` in `bytes`; `at` is
 * moved past its data, where the next one in an `.m2d` or a model starts.
 * Fails on a kind of picture not seen (other than 1 or 2 bytes a pixel, or
 * 1 without a palette) or data cut short.
 */
Error parsePicture(const std::vector<uint8_t> &bytes, size_t &at, Picture &out);

/** A `.mgp` file: one picture at its start. */
Error parsePicture(const std::vector<uint8_t> &bytes, Picture &out);

/** An `.m2d` file: a 32-bit count, then that many pictures, and nothing after them. */
Error parsePictureList(const std::vector<uint8_t> &bytes, std::vector<Picture> &out);

/** The picture as RGBA: by its palette or RGB555 scaled to eight bits a channel, the alpha plane's or opaque. */
image::Image pictureToImage(const Picture &pic);

} // namespace reluva::surfacethunder
