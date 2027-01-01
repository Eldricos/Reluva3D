// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "video/frame_decoder.h"

#include <cstdint>

namespace reluva::msvideo1 {

/**
 * Microsoft Video 1 ('CRAM', 'MSVC'), the codec of many AVIs made with
 * Video for Windows (docs/common/video/msvideo1.md). The picture is 4x4
 * blocks, from the bottom left. Each is one colour, two colours chosen
 * pixel by pixel, two for each quarter, or skipped (kept from the frame
 * before), in RGB555 or as indices into a palette.
 */
class Decoder : public video::FrameDecoder {
public:
    /**
     * A decoder for pictures of this size, the first one black.
     * @param bits  16 for RGB555, 8 for a palette's indices.
     * @param exact Whether 5-bit colours are widened with zeros, as by
     *              Windows' codec, not by repeating their top bits.
     */
    Decoder(int width, int height, int bits, bool exact = false);

    /** The palette of an 8-bit stream. */
    void setPalette(const video::MoviePalette &colors) override { _picture.setPalette(colors); }

    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was. False if it's cut short, keeping what was drawn.
     */
    bool decode(const uint8_t *data, uint32_t size) override;

    /** The picture: RGBA32, opaque. */
    const Surface &surface() const override { return _picture.surface(); }

private:
    // A colour as stored, as the picture takes it.
    uint32_t color(uint32_t value) const {
        if (_bits == 8)
            return value;
        return _exact ? video::rgb555Shifted(value) : video::rgb555(value);
    }

    int _bits;
    bool _exact;
    video::Picture _picture;
};

} // namespace reluva::msvideo1
