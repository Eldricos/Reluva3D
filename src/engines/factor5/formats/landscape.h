// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::factor5 {

/** A side of a tile, in points of height: neighbours share the ones on their edge. */
constexpr int kTilePoints = 5;

/** A level's landscape, its `hmp` file (docs/engines/factor5/games/rogue/formats/landscape.md). */
struct Landscape {
    struct Tile {
        uint16_t texture = 0; // in the level's `_TEX` list
        int8_t low = 0;
        int8_t high = 0;
        std::array<int8_t, size_t(kTilePoints) * kTilePoints> heights{}; // row by row
    };
    /** A light: its colour (0 to 255 a part), and which way it shines or where it is. */
    struct Light {
        std::array<float, 3> color{};
        std::array<float, 4> place{}; // the last is 0 for a direction
    };
    std::array<float, 3> scale{}; // a point's step across, a height's, a point's step down
    int w = 0;                    // in tiles
    int h = 0;
    int textures = 0;
    std::vector<uint16_t> map; // each place's tile, row by row
    std::vector<Tile> tiles;
    std::vector<Light> lights;

    /** The height at a point, (w * 4 + 1) by (h * 4 + 1) of them. */
    int heightAt(int x, int y) const;
};

/** Reads a level's `hmp` file. */
Error parseLandscape(std::span<const uint8_t> data, Landscape &out);

/** Reads a level's `_TEX` file: for each number a tile may have, a texture in its `_TEXT` file. */
Error parseTextureList(std::span<const uint8_t> data, std::vector<uint32_t> &out);

/** Reads a level's `_TEXT` file, the landscape's textures. */
Error parseLandscapeTextures(std::span<const uint8_t> data, std::vector<image::Image> &out);

/** The files' layout, for the tests that build them. */
///@{
constexpr size_t kLandscapeHeader = 40;
constexpr size_t kLandscapeTileSize = 30;
constexpr size_t kLandscapeLightSize = 32;
constexpr int kLandscapeTextureSide = 64;
constexpr size_t kLandscapeTextureSize = 2096; // 4 bits a pixel, then 16 colours
///@}

} // namespace reluva::factor5
