// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace reluva::video {

/** A film's pictures as Video for Windows describes them: a stream's handler, and its BITMAPINFO. */
struct FrameFormat {
    uint32_t handler = 0;     // the codec's four-character code, or 0
    uint32_t compression = 0; // the header's: a codec's code, or BI_RGB, BI_RLE8 or BI_BITFIELDS (0, 1, 3)
    int width = 0;
    int height = 0;
    bool topDown = false;                                  // an uncompressed picture's rows, the top one first
    int bits = 0;                                          // a pixel
    std::array<uint32_t, 256> palette{};                   // 0x00rrggbb
    std::array<uint32_t, 3> masks{0x7c00, 0x03e0, 0x001f}; // BI_BITFIELDS' red, green and blue

    bool operator==(const FrameFormat &) const = default;
};

/**
 * One film's frames decoded, in any codec a program of the 1990s could count
 * on Windows for: Cinepak, Microsoft Video 1, Indeo 5, Microsoft RLE and
 * uncompressed pictures (docs/common/video/frame-decoder.md).
 */
class FrameDecoder {
public:
    /** The decoder for a format; null if there's none here. */
    static std::unique_ptr<FrameDecoder> make(const FrameFormat &format);
    virtual ~FrameDecoder() = default;

    /**
     * Decodes the next frame onto the picture. An empty one (a dropped
     * frame) leaves it as it was. False if it's damaged or cut short,
     * keeping what was drawn.
     */
    virtual bool decode(const uint8_t *data, size_t size) = 0;
    /** The picture: RGBA32, opaque, the format's size; black before the first frame. */
    virtual const Surface &picture() const = 0;
};

} // namespace reluva::video
