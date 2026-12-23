// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>

namespace reluva::msvideo1 {

/**
 * Microsoft Video 1 ('CRAM', 'MSVC'), the codec of many AVIs made with
 * Video for Windows (docs/common/video/msvideo1.md). The picture is 4x4
 * blocks, from the bottom left. Each is one colour, two colours chosen
 * pixel by pixel, two for each quarter, or skipped (kept from the frame
 * before), in RGB555 or as indices into a palette.
 */
class Decoder {
public:
    /**
     * A decoder for pictures of this size, the first one black.
     * @param bits 16 for RGB555, 8 for a palette's indices.
     */
    Decoder(int width, int height, int bits);

    /** The palette of an 8-bit stream: 0x00rrggbb each. */
    void setPalette(const std::array<uint32_t, 256> &colors) { _palette = colors; }

    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was. False if it's cut short, keeping what was drawn.
     */
    bool decode(const uint8_t *data, uint32_t size);

    /** The picture: RGBA32, opaque. */
    const Surface &surface() const { return _picture; }

private:
    void put(int x, int y, uint32_t rgb);
    uint32_t color(uint32_t value) const;

    int _width;
    int _height;
    int _bits;
    std::array<uint32_t, 256> _palette{};
    Surface _picture;
};

} // namespace reluva::msvideo1
