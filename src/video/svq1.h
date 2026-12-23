// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <vector>

namespace reluva::svq1 {

/**
 * Sorenson Video 1 ('SVQ1'), QuickTime's main codec of 1998 to 2002
 * (docs/common/video/svq1.md). Each plane is 16x16 blocks, halved again and
 * again down to 4x2 where the picture needs it; a block is a mean and up to
 * six vectors added from fixed tables, over nothing or over the last
 * picture moved by a motion vector. Colour is kept for every 4x4 pixels.
 */
class Decoder {
public:
    /** A decoder for pictures of this size, the first one black. */
    Decoder(int width, int height);

    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was. False on damage, or on a first frame that needs
     * one before it, keeping the last picture.
     */
    bool decode(const uint8_t *data, uint32_t size);

    /** The picture: RGBA32, opaque. */
    const Surface &surface() const { return _picture; }
    /** One of the last frame's planes: 0 Y, 1 U, 2 V, the latter two a quarter of the size each way. */
    std::vector<uint8_t> plane(int which) const;

private:
    struct Plane {
        int width = 0; // whole blocks, as the picture is coded
        int height = 0;
        std::vector<uint8_t> pixels;
    };
    struct Frame {
        int width = 0;
        int height = 0;
        Plane planes[3];
    };

    void convert();

    int _width;
    int _height;
    bool _hasReference = false;
    Frame _reference; // what the next inter frame is made from
    Frame _shown;     // the last frame decoded: a droppable one isn't a reference
    Surface _picture;
};

} // namespace reluva::svq1
