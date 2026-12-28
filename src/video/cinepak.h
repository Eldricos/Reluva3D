// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "video/frame_decoder.h"

#include <cstdint>
#include <vector>

namespace reluva::cinepak {

/**
 * Cinepak ('cvid'), the video codec of many 1990s games' AVI and QuickTime
 * files (docs/common/video/cinepak.md). A frame is made of horizontal strips;
 * each 4x4 block is drawn from codebooks of 2x2 YUV cells, one cell
 * stretched over the whole block (V1) or four of them (V4). Codebooks carry
 * over from frame to frame, and down from one strip to the next unless the
 * frame says otherwise; blocks an inter frame skips keep the last picture.
 */
class Decoder : public video::FrameDecoder {
public:
    /** A decoder for pictures of this size, the first one black. */
    Decoder(int width, int height);

    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was; false if the frame, or a strip's header, is
     * cut short. Damage inside a frame stops that part of it, keeping what
     * was drawn.
     */
    bool decode(const uint8_t *data, uint32_t size) override;

    /** The picture's size in pixels. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** The picture: RGBA32, opaque. */
    const Surface &surface() const override { return _picture; }

private:
    struct Cell {
        uint8_t y[4];
        int8_t u;
        int8_t v;
    };
    struct Strip {
        Cell v1[256];
        Cell v4[256];
    };

    static void decodeCodebook(Cell *codebook, int chunk, const uint8_t *data, const uint8_t *end);
    bool decodeVectors(const Strip &strip, int chunk, int top, int bottom, const uint8_t *data, const uint8_t *end);

    int _width;
    int _height;
    Surface _picture;
    std::vector<Strip> _strips;
};

} // namespace reluva::cinepak
