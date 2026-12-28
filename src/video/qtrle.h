// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>

namespace reluva::qtrle {

/**
 * Apple Animation ('rle '), QuickTime's lossless codec
 * (docs/common/video/qtrle.md): each line runs of pixels, copied, repeated
 * or skipped (kept from the frame before). 24 and 32-bit pictures only.
 */
class Decoder {
public:
    /**
     * A decoder for pictures of this size, the first one black.
     * @param depth 24, or 32 for pictures with alpha.
     */
    Decoder(int width, int height, int depth);

    /**
     * Decodes a frame onto the picture. A frame of under 8 bytes leaves it
     * as it was. False if it's cut short or damaged, keeping what was drawn.
     */
    bool decode(const uint8_t *data, uint32_t size);

    /** The picture: RGBA32. */
    const Surface &surface() const { return _picture; }

private:
    int _bytes; // a pixel's
    Surface _picture;
};

} // namespace reluva::qtrle
