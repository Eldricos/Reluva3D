// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>

namespace reluva::rpza {

/**
 * Apple Video ('rpza'), QuickTime's first codec for 16-bit pictures
 * (docs/common/video/rpza.md): 4x4 blocks of RGB555, each one colour, four
 * between two given, 16 given, or skipped (kept from the frame before).
 */
class Decoder {
public:
    /** A decoder for pictures of this size, the first one black. */
    Decoder(int width, int height);

    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was. False if it's cut short or damaged, keeping
     * what was drawn.
     */
    bool decode(const uint8_t *data, uint32_t size);

    /** The picture: RGBA32, opaque. */
    const Surface &surface() const { return _picture; }

private:
    void put(int block, const uint16_t *colors);

    int _blocksWide;
    int _blocksHigh;
    Surface _picture;
};

} // namespace reluva::rpza
