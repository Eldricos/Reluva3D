// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reluva::mpeg1 {

/** How a picture is coded (picture_coding_type): D pictures, 4, aren't decoded. */
enum PictureType : uint8_t {
    kIntra = 1,         // by itself
    kPredicted = 2,     // from the I or P picture before
    kBidirectional = 3, // from those before and after; no other is made from it
};

/** A picture in YCbCr, 4:2:0, in whole macroblocks: as wide and high as they make it. */
struct Planes {
    int width = 0; // of the luma; the chroma's is half
    int height = 0;
    std::array<std::vector<uint8_t>, 3> samples; // Y, Cb, Cr
};

/** What a video stream's sequence header says. */
struct Sequence {
    int width = 0;
    int height = 0;
    double frameMs = 0;
    std::array<uint8_t, 64> intraMatrix{}; // both in raster order
    std::array<uint8_t, 64> otherMatrix{};

    /** Reads one from after its start code; false if it's damaged, or has no rate or size. */
    bool read(const uint8_t *data, size_t size);
};

/**
 * MPEG-1 video (ISO/IEC 11172-2), a picture at a time in the order they're
 * coded: docs/common/video/mpeg1.md. Film (video/mpeg1_film.h) plays files.
 */
class VideoDecoder {
public:
    /** Starts again with pictures of this sequence, or goes on with the same size's. */
    void setSequence(const Sequence &sequence);
    /**
     * Decodes a picture: what follows its start code, to the next
     * picture's. What's damaged stays as it was in the picture it's made from.
     * @return False if it's of no type known here, or made from one that
     *         hasn't been decoded.
     */
    bool decode(const uint8_t *data, size_t size);
    /** The picture last decoded, unless recalled. */
    const Planes &planes() const { return _frames[size_t(_current)]; }
    /** Makes that the last I or P picture again. */
    void recall() { _current = _newer; }
    /** Forgets the pictures others are made from. */
    void forget() { _references = 0; }

private:
    class Slice;

    Sequence _sequence;
    std::array<Planes, 3> _frames; // the two others are made from, and a B picture
    int _current = 0;
    int _older = 1; // of the I and P pictures, by where they are in _frames
    int _newer = 0;
    int _references = 0; // how many of them there are
};

/** The `width` by `height` at the top left of a picture as RGBA, opaque: BT.601's, each chroma sample on its four pixels. */
void toSurface(const Planes &planes, int width, int height, Surface &out);

} // namespace reluva::mpeg1
