// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>

namespace reluva::smc {

/**
 * Apple Graphics ('smc '), QuickTime's codec for 8-bit pictures
 * (docs/common/video/smc.md): 4x4 blocks of 1, 2, 4, 8 or 16 colours, or
 * skipped, or the last ones again. Each frame starts its colour lists anew.
 */
class Decoder {
public:
    /** A decoder for pictures of this size, the first one all colour 0. */
    Decoder(int width, int height);

    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was. False if it's cut short or damaged, keeping
     * what was drawn.
     */
    bool decode(const uint8_t *data, uint32_t size);

    /** The picture: CLUT8, of the movie's own palette. */
    const Surface &surface() const { return _picture; }

private:
    void put(int block, const std::array<uint8_t, 16> &pixels);
    std::array<uint8_t, 16> take(int block) const;

    int _blocksWide;
    int _blocksHigh;
    Surface _picture;
};

} // namespace reluva::smc
