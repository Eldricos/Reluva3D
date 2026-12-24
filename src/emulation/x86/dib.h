// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"
#include "video/frame_decoder.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace reluva::x86 {

/**
 * A picture's format as programs pass it to Video for Windows: a
 * BITMAPINFOHEADER, with what follows it (its colours or masks).
 */
struct Dib {
    int width = 0;
    int height = 0; // never below 0
    bool topDown = false;
    int bits = 0;
    uint32_t compression = 0;
    uint32_t sizeImage = 0; // a compressed frame's bytes
    uint32_t colors = 0;    // in its table; none past 8 bits
    std::array<uint32_t, 256> palette{};
    std::array<uint32_t, 3> masks{0x7c00, 0x03e0, 0x001f};

    /** Reads one; nothing if it isn't there. */
    ///@{
    static std::optional<Dib> read(Cpu &c, uint32_t at);
    static std::optional<Dib> read(const uint8_t *data, size_t size);
    ///@}
    /** An uncompressed one for pictures of this size, the bottom row first. */
    static Dib uncompressed(int width, int height, int bits);

    /**
     * What its frames are decoded to unless something else is asked for: 8
     * bits in its own colours, or 24. In 8 bits asked for, those of a film
     * with more are WinG's.
     * @param bits at most this many, rounded up to a depth there is; 0 for the usual
     */
    Dib decoded(int bits = 0) const;

    /** Whether it's one pictures are written in: uncompressed, of 8, 16, 24 or 32 bits. */
    bool writable() const;
    /** The bytes a row takes, and all of them. */
    ///@{
    uint32_t stride() const { return uint32_t((int64_t(width) * bits + 31) / 32 * 4); }
    uint32_t imageSize() const { return stride() * uint32_t(height); }
    ///@}
    /** The bytes of its header, and its colours or masks. */
    uint32_t headerSize() const { return 40 + 4 * colors + (compression == 3 ? 12 : 0); }
    /** Writes those, `at` having room for them. */
    void write(Cpu &c, uint32_t at) const;
    /** What decodes its frames, by the stream's handler too, or 0. */
    video::FrameFormat frameFormat(uint32_t handler) const;

    /** A part of a picture: left, top, width and height, from its top left. */
    using Rect = std::array<int, 4>;
    /**
     * Writes a part of `picture` over a part of the pixels at `at`,
     * stretched to fit, in the nearest colours of 8 bits' table. False if
     * the memory isn't there or a part is outside.
     * @param numbers For 8 bits: the picture's blues are the pixels' values, whatever the table.
     */
    bool writePixels(Cpu &c, uint32_t at, const Surface &picture, const Rect &from, const Rect &to,
                     bool numbers = false) const;
};

} // namespace reluva::x86
