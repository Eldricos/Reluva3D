// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <cstdint>

namespace reluva::image {

/** The block-compressed formats' FourCCs, as DDS files and Direct3D name them. */
enum : uint32_t { kDxt1 = 0x31545844, kDxt2 = 0x32545844, kDxt3 = 0x33545844, kDxt4 = 0x34545844, kDxt5 = 0x35545844 };

/** Whether a FourCC is one of DXT1 to DXT5. */
bool isDxt(uint32_t fourCC);
/** The bytes a block of 4 x 4 pixels takes: 8 for DXT1, 16 for DXT2 to DXT5. */
inline size_t dxtBlockBytes(uint32_t fourCC) {
    return fourCC == kDxt1 ? 8 : 16;
}

/**
 * A block of DXT1 to DXT5 (docs/common/graphics/dds.md) as its 16 pixels,
 * 0xAARRGGBB, by rows. DXT2 and DXT4 are read as DXT3 and DXT5: their
 * colours stay multiplied by the alpha, as they're stored.
 */
void decodeDxtBlock(uint32_t fourCC, const uint8_t *block, uint32_t pixels[16]);

} // namespace reluva::image
