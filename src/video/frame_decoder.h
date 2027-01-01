// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace reluva::video {

/** 256 colours, 0x00rrggbb each. */
using MoviePalette = std::array<uint32_t, 256>;

/** One codec's decoder, whatever file its frames came in: each frame is drawn onto the picture before. */
class FrameDecoder {
public:
    virtual ~FrameDecoder() = default;
    /**
     * Decodes a frame onto the picture. An empty frame (a dropped one)
     * leaves it as it was. False if it's damaged, keeping what was drawn.
     */
    virtual bool decode(const uint8_t *data, uint32_t size) = 0;
    /** The colours of a picture that uses a palette, from now on and for what's already drawn. */
    virtual void setPalette(const MoviePalette &) {}
    /** The picture: RGBA32, opaque. */
    virtual const Surface &surface() const = 0;
};

/**
 * The picture a decoder draws, black at first: in RGB, or as indices into
 * a palette, which can then change under it.
 */
class Picture {
public:
    /** A picture of this size. @param indexed Whether it holds indices, not RGB. */
    Picture(int width, int height, bool indexed);

    /** Its size in pixels. */
    ///@{
    int width() const { return _surface.w; }
    int height() const { return _surface.h; }
    ///@}
    /** Sets a pixel, if it's in the picture. @param color An index, or 0x00rrggbb. */
    void set(int x, int y, uint32_t color) {
        if (x < 0 || y < 0 || x >= _surface.w || y >= _surface.h)
            return;
        if (_indexed) {
            _indices[size_t(y) * size_t(_surface.w) + size_t(x)] = uint8_t(color);
            color = _palette[color & 0xff];
        }
        store(_surface.row(y) + size_t(x) * 4, color);
    }
    /** The colours of the indices, those already set too. */
    void setPalette(const MoviePalette &palette);
    /** The picture so far: RGBA32, opaque. */
    const Surface &surface() const { return _surface; }

private:
    static void store(uint8_t *p, uint32_t rgb) {
        p[0] = uint8_t(rgb >> 16);
        p[1] = uint8_t(rgb >> 8);
        p[2] = uint8_t(rgb);
    }

    Surface _surface;
    bool _indexed;
    MoviePalette _palette{};
    std::vector<uint8_t> _indices; // when indexed
};

/** RGB555 as 0x00rrggbb, each 5 bits widened to 8 by repeating its top bits. */
constexpr uint32_t rgb555(uint32_t value) {
    const uint32_t r = (value >> 10) & 0x1f;
    const uint32_t g = (value >> 5) & 0x1f;
    const uint32_t b = value & 0x1f;
    return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2);
}

/** RGB555 as 0x00rrggbb, each 5 bits widened to 8 with zeros below them. */
constexpr uint32_t rgb555Shifted(uint32_t value) {
    return (value & 0x7c00) << 9 | (value & 0x3e0) << 6 | (value & 0x1f) << 3;
}

/** A bitmap header's compression, where it isn't a codec's code. */
///@{
constexpr uint32_t kUncompressed = 0; // BI_RGB
constexpr uint32_t kRle8 = 1;         // BI_RLE8
constexpr uint32_t kRle4 = 2;         // BI_RLE4
constexpr uint32_t kBitFields = 3;    // BI_BITFIELDS: uncompressed, with masks for the colours
///@}

/**
 * A decoder for a Video for Windows codec: kUncompressed and the like, or a
 * four-character code. Null for one there's none for, or for a picture of no
 * size or too large.
 * @param bits    A pixel's, as the file has it.
 * @param topDown Whether uncompressed frames start at the top row.
 */
std::unique_ptr<FrameDecoder> makeWindowsDecoder(uint32_t codec, int width, int height, int bits, bool topDown = false);

/** A film's pictures as Video for Windows describes them: a stream's handler, and its BITMAPINFO. */
struct FrameFormat {
    uint32_t handler = 0;     // the codec's four-character code, or 0
    uint32_t compression = 0; // the header's: a codec's code, or kUncompressed and the like
    int width = 0;
    int height = 0;
    bool topDown = false; // an uncompressed picture's rows, the top one first
    int bits = 0;         // a pixel
    MoviePalette palette{};
    std::array<uint32_t, 3> masks{}; // kBitFields' red, green and blue

    /** Whether one decoder serves both. */
    bool operator==(const FrameFormat &) const = default;
};
/**
 * A decoder for a program's film, its palette set: in any codec
 * makeWindowsDecoder() has, in Indeo 5, or in kBitFields. By its
 * compression, or else by its handler. Null if there's none here. Its
 * colours are to the bit what Windows' own codec gave, as programs compare them.
 */
std::unique_ptr<FrameDecoder> makeWindowsDecoder(const FrameFormat &format);

/** As the first for a QuickTime movie's codec, always a four-character code. */
std::unique_ptr<FrameDecoder> makeQuickTimeDecoder(uint32_t codec, int width, int height, int bits);

/**
 * The colours a QuickTime movie with none of its own is in: a Macintosh's
 * for 8 bits; for fewer, or `grey`, evenly spaced greys, from white to black.
 */
MoviePalette macPalette(int bits, bool grey);

} // namespace reluva::video
