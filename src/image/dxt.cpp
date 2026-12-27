// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DXT1 to DXT5's blocks, by their FourCCs: the renderer's decoder of BC1
// to BC3 (graphics/bc_decode.cpp), which DXT2 and DXT4 share.

#include "image/dxt.h"

#include "graphics/bc_decode.h"

namespace reluva::image {

bool isDxt(uint32_t fourCC) {
    return fourCC == kDxt1 || fourCC == kDxt2 || fourCC == kDxt3 || fourCC == kDxt4 || fourCC == kDxt5;
}

gfx::TextureFormat dxtFormat(uint32_t fourCC) {
    return fourCC == kDxt1                      ? gfx::TextureFormat::kBc1
           : fourCC == kDxt2 || fourCC == kDxt3 ? gfx::TextureFormat::kBc2
                                                : gfx::TextureFormat::kBc3;
}

void decodeDxtBlock(uint32_t fourCC, const uint8_t *block, uint32_t pixels[16]) {
    gfx::decodeBlock(dxtFormat(fourCC), block, pixels);
}

} // namespace reluva::image
