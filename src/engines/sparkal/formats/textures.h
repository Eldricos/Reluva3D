// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace reluva::sparkal {

/** One picture of a texture file: palette indices, row by row from the top. */
struct Texture {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;

    /** The index at `x`, `y`; 0 outside it. */
    uint8_t at(int x, int y) const {
        return x < 0 || y < 0 || x >= width || y >= height ? 0 : pixels[size_t(y) * size_t(width) + size_t(x)];
    }
};

/**
 * Maxis's texture files, named `.BMP` but not Windows bitmaps: a count of
 * pictures, then each, 8 bits a pixel, without a palette of its own
 * (docs/engines/sparkal/games/streets/formats/textures.md). The game's
 * are SIM3D.BMP (the models' textures), SKY.BMP and SKYDARK.BMP,
 * TILED1.BMP and PANELS.BMP.
 */
class TextureFile {
public:
    /** Reads a texture file. */
    Error open(const std::filesystem::path &path);
    /** Reads a file from its bytes; every picture must be where its rows say. */
    Error read(const std::vector<uint8_t> &bytes);

    /** Its pictures, in the file's order: a face's texture is its number here. */
    const std::vector<Texture> &textures() const { return _textures; }

private:
    std::vector<Texture> _textures;
};

} // namespace reluva::sparkal
