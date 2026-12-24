// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::starcraft {

/** 256 colours, each red, green and blue. */
using Palette = std::array<uint8_t, 768>;

/** A picture of palette indices, rows from the top. */
struct IndexedImage {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> pixels;
};

/** The picture in a palette's colours; with `transparent`, index 0 is see-through. */
image::Image colour(const IndexedImage &picture, const Palette &palette, bool transparent = false);

/** A .pcx file of 256 colours (docs/engines/starcraft/formats/pcx.md). */
Error readPcx(std::span<const uint8_t> data, IndexedImage &picture, Palette &palette);

/** A .wpe file, a tileset's palette (docs/engines/starcraft/formats/terrain.md). */
Error readWpe(std::span<const uint8_t> data, Palette &palette);

/** A .grp file: pictures that share a canvas (docs/engines/starcraft/formats/grp.md). */
class Grp {
public:
    /** Reads every frame. */
    Error open(std::span<const uint8_t> data);

    int width() const { return _width; }
    int height() const { return _height; }
    size_t frames() const { return _frames.size(); }
    /** A frame on the canvas, index 0 where nothing is drawn. */
    IndexedImage frame(size_t index) const;

private:
    struct Frame {
        int x;
        int y;
        IndexedImage picture;
    };

    int _width = 0;
    int _height = 0;
    std::vector<Frame> _frames;
};

} // namespace reluva::starcraft
