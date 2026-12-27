// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/gfx3d.h"

#include <cstdint>

namespace reluva::gfx {

/**
 * A block of BC1, BC2 or BC3 (DXT1, DXT3, DXT5; docs/common/graphics/dds.md)
 * as its 16 texels, 0xAARRGGBB, by rows. DXT2 and DXT4 decode as BC2 and
 * BC3, their colours left multiplied by the alpha, as they're stored.
 */
void decodeBlock(TextureFormat format, const uint8_t *block, uint32_t texels[16]);

/**
 * A level of `format` (textureBytes() of it at `data`) as RGBA8, bytes R,
 * G, B, A, w x h x d of them; RGBA8 is copied. Not for floats.
 */
void decodeLevel(TextureFormat format, int w, int h, int d, const uint8_t *data, uint8_t *rgba);

} // namespace reluva::gfx
