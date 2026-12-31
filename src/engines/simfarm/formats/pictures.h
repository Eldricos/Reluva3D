// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::simfarm {

constexpr int kTile = 16; // a tile's width and height

/** A picture in Windows' 16 colours. */
struct Picture {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> dots; // 0 to 15, rows top to bottom

    Picture() = default;
    Picture(int width, int height) : w(width), h(height), dots(size_t(width) * size_t(height)) {}
    /** A dot; not checked against the size. */
    ///@{
    uint8_t &dot(int x, int y) { return dots[size_t(y) * size_t(w) + size_t(x)]; }
    uint8_t dot(int x, int y) const { return dots[size_t(y) * size_t(w) + size_t(x)]; }
    ///@}
};

/** The picture in full colour. */
image::Image toImage(const Picture &picture);

/** A picture kept as four planes; black where `data` runs out. */
Picture readPlanes(std::span<const uint8_t> data, int w, int h);

/** Pictures of 16x16 one after another, in planes, side by side in rows of `across`. */
Picture readTiles(std::span<const uint8_t> data, int across);

/** The pictures in one of the archive's `.btl` files, each 112 wide (formats/pictures.md). */
Error readPictures(std::span<const uint8_t> file, std::vector<Picture> &out);

/** A bitmap in the program, with the name it's asked for by. */
struct ProgramPicture {
    std::string name;
    Picture picture;
};

/** Every bitmap of 16 colours in the program, WSIMFARM.EXE. */
Error readProgramPictures(const std::vector<uint8_t> &program, std::vector<ProgramPicture> &out);

} // namespace reluva::simfarm
