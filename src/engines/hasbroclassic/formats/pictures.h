// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::hasbroclassic {

using Palette = std::array<Color, 256>;

/** Reads the game's palette (Classic.col): docs/engines/hasbroclassic/games/classiccard/formats/col.md. */
Error readPalette(std::span<const uint8_t> data, Palette &out);

/** A picture's place on the 800 by 600 screen, and its size, in pixels. */
struct PictureInfo {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

/**
 * A file of pictures (.obj), or of a font's letters (.spr):
 * docs/engines/hasbroclassic/games/classiccard/formats/obj.md.
 */
class PictureFile {
public:
    /** Reads the table and every picture's header; on an error it has none. */
    Error open(std::vector<uint8_t> data);
    const std::vector<PictureInfo> &pictures() const { return _pictures; }
    /** Unpacks picture `index`, its see-through pixels with an alpha of 0. */
    Error decode(size_t index, const Palette &palette, image::Image &out) const;

private:
    struct Rows {
        size_t offset = 0;
        size_t size = 0;
    };
    std::vector<uint8_t> _data;
    std::vector<PictureInfo> _pictures;
    std::vector<Rows> _rows; // where each picture's are in _data
};

} // namespace reluva::hasbroclassic
