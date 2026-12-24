// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "video/frame_decoder.h"

namespace reluva::video {

/** Uncompressed frames: a Windows bitmap's pixels each (docs/common/video/dib-video.md). */
class DibVideoDecoder : public FrameDecoder {
public:
    /** @param topDown Whether the first row stored is the picture's top one, not its bottom one. */
    DibVideoDecoder(int width, int height, int bits, bool topDown);
    /** Whether pixels of so many bits are read: 1, 4 and 8 with a palette, 16 (RGB555), 24 and 32. */
    static bool takes(int bits);

    bool decode(const uint8_t *data, uint32_t size) override;
    void setPalette(const MoviePalette &palette) override { _picture.setPalette(palette); }
    const Surface &surface() const override { return _picture.surface(); }

private:
    int _bits;
    bool _topDown;
    Picture _picture;
};

/** Uncompressed frames of 16 or 32 bits whose format says where each colour's bits are (kBitFields). */
class MaskedVideoDecoder : public FrameDecoder {
public:
    /** For a format of 16 or 32 bits, with its masks. */
    explicit MaskedVideoDecoder(const FrameFormat &format)
        : _format(format), _picture(format.width, format.height, false) {}

    bool decode(const uint8_t *data, uint32_t size) override;
    const Surface &surface() const override { return _picture.surface(); }

private:
    FrameFormat _format;
    Picture _picture;
};

/** QuickTime's uncompressed frames ("raw "): top row first, big-endian (docs/common/video/mov.md). */
class QuickTimeRawDecoder : public FrameDecoder {
public:
    /** @param bits 1, 2, 4 or 8 with a palette, 16 (RGB555), 24 (RGB) or 32 (a byte unused, then RGB). */
    QuickTimeRawDecoder(int width, int height, int bits);

    bool decode(const uint8_t *data, uint32_t size) override;
    void setPalette(const MoviePalette &palette) override { _picture.setPalette(palette); }
    const Surface &surface() const override { return _picture.surface(); }

private:
    int _bits;
    Picture _picture;
};

/**
 * Microsoft RLE (docs/common/video/dib-video.md): a Windows bitmap's RLE8 or
 * RLE4, each frame drawn over the last. A frame may be uncompressed too.
 */
class RleVideoDecoder : public FrameDecoder {
public:
    /** @param bits 8 or 4. */
    RleVideoDecoder(int width, int height, int bits);

    bool decode(const uint8_t *data, uint32_t size) override;
    void setPalette(const MoviePalette &palette) override { _picture.setPalette(palette); }
    const Surface &surface() const override { return _picture.surface(); }

private:
    int _bits;
    Picture _picture;
};

} // namespace reluva::video
