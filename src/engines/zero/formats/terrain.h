// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/ucfb.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** The most textures a patch of ground mixes. */
constexpr size_t kMostPatchTextures = 3;

/** A point of the ground. */
struct TerrainVertex {
    gfx::Vec3 position{}; ///< In the world.
    gfx::Vec3 normal{};
    std::array<uint8_t, 3> color{};                  ///< The light on it, worked out beforehand.
    std::array<float, kMostPatchTextures> weights{}; ///< How much of each of the patch's textures.
};

/** A square of ground, eight cells across. */
struct TerrainPatch {
    std::vector<uint8_t> textures; ///< Indexes in the terrain's, up to kMostPatchTextures.
    std::vector<TerrainVertex> vertices;
    std::vector<uint32_t> indices; ///< Three a triangle.
};

/** Still water, a layer of it. */
struct Water {
    std::string texture; ///< Empty in some maps.
    float height = 0;
    std::array<uint8_t, 4> color{}; ///< RGBA.
    int across = 0;                 ///< How many cells, either way.
    float cell = 0;                 ///< A cell's size.
    std::vector<bool> cells;        ///< Where there's water, x first.
};

/** A "tern" chunk: a map's ground (docs/engines/zero/games/swbf/formats/terrain.md). */
struct Terrain {
    std::string name;
    float cell = 0;                    ///< A cell's size.
    std::vector<std::string> textures; ///< Up to 16; empty where there's none.
    std::vector<float> tileSizes;      ///< How far each texture goes before it repeats.
    std::string detail;                ///< A picture over them all, near by.
    std::vector<TerrainPatch> patches;
    std::vector<Water> water;
};

/** Reads a "tern" chunk; its coarse copy for the distance is left out. */
Error readTerrain(const UcfbChunk &chunk, Terrain &out);

} // namespace reluva::zero
