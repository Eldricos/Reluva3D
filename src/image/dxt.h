// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>

namespace reluva::image {

/**
 * The block-compressed texture formats, as Microsoft's DirectX
 * documentation describes them: 4 x 4 pixels a block. DXT2 and DXT4 are
 * DXT3 and DXT5 with the colours multiplied by alpha already, and decode
 * as they do.
 */
enum class DXTFormat : uint8_t { kDXT1, kDXT3, kDXT5 };

/** A block's bytes: 8 for DXT1, else 16. */
constexpr size_t dxtBlockBytes(DXTFormat format) {
    return format == DXTFormat::kDXT1 ? 8 : 16;
}

/** The bytes of a `w` x `h` picture, each side rounded up to whole blocks. */
size_t dxtBytes(DXTFormat format, int w, int h);

/**
 * One block as 16 pixels by rows, 4 bytes each, R, G, B, A. DXT1's
 * blocks whose first colour isn't greater than the second have three
 * colours and transparent black.
 */
void decodeDXTBlock(DXTFormat format, const uint8_t *block, uint8_t rgba[64]);

/**
 * A `w` x `h` picture of blocks, rows of blocks top first; pixels past
 * the picture's edge in its last blocks are dropped.
 * @return An error if `size` is less than dxtBytes(); `out` is then empty.
 */
Error decodeDXT(DXTFormat format, const uint8_t *data, size_t size, int w, int h, Image &out);

} // namespace reluva::image
