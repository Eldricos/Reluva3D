// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/odyssey/formats/txi.h"

#include "common/types.h"
#include "image/image.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::odyssey {

/**
 * A texture (TPC), as docs/engines/odyssey/games/kotor/formats/tpc.md
 * describes: its pixels in layers (one; a cube map's six faces; an
 * animated sheet's frames), each with its chain of levels, and the TXI
 * after them. It keeps the whole file, and decodes a level when asked.
 */
class TPC {
public:
    /** How the pixels are stored. */
    enum class Format : uint8_t { kDXT1, kDXT5, kRGBA, kRGB, kGrey };

    /** One level of a layer: its size and where its bytes lie. */
    struct Level {
        int width = 0;
        int height = 0;
        size_t offset = 0;
        size_t size = 0;
    };

    /**
     * Reads a texture from its bytes, which it keeps.
     * @return An error naming what doesn't read: a format the page doesn't
     * list, a size not a power of two, pixels running past the end. The
     * texture is then empty.
     */
    Error load(std::vector<uint8_t> bytes);

    Format format() const { return _format; }
    /** A layer's top level's size: a face's or a frame's, not the whole sheet's. */
    ///@{
    int width() const { return _layers.empty() ? 0 : _layers[0][0].width; }
    int height() const { return _layers.empty() ? 0 : _layers[0][0].height; }
    ///@}
    /** The header's float: 1, or near the mean alpha ([open](tpc.md#open-questions)). */
    float alphaMean() const { return _alphaMean; }
    /** The layers: 1, 6 for a cube map, numx x numy for an animated sheet. */
    const std::vector<std::vector<Level>> &layers() const { return _layers; }
    bool cube() const { return _cube; }
    /** The text after the pixels, as written ("" for none). */
    const std::string &text() const { return _text; }
    /** Its settings. */
    const TXI &txi() const { return _txi; }

    /**
     * A level of a layer as RGBA, its top row first (the file's rows run
     * from the bottom up).
     * @return An error if there's no such level; `out` is then empty.
     */
    Error decode(size_t layer, size_t level, image::Image &out) const;

    /** A format's name: "DXT1", "DXT5", "RGBA", "RGB", "grey". */
    static const char *name(Format format);

private:
    std::vector<uint8_t> _bytes;
    Format _format = Format::kRGBA;
    float _alphaMean = 1;
    bool _cube = false;
    std::vector<std::vector<Level>> _layers;
    std::string _text;
    TXI _txi;
};

} // namespace reluva::odyssey
