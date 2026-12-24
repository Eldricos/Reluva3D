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

/** Still water; how it looks is among the map's effects (WaterLook). */
struct Water {
    float height = 0;
    int across = 0;          ///< How many cells, either way.
    float cell = 0;          ///< A cell's size.
    int units = 1;           ///< How many units, by which WaterLook goes, along a cell.
    std::vector<bool> cells; ///< Where there's water, x first.
};

/** How many cells the map of what grows has, either way. */
constexpr int kFoliageAcross = 512;

/** The ground again, coarse, for the distance. */
struct FarTerrain {
    std::vector<gfx::Vec3> positions; ///< In the world.
    std::vector<uint32_t> indices;    ///< Three a triangle.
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
    FarTerrain far; ///< Empty in some maps.
    /**
     * What grows on each cell of kFoliageAcross x kFoliageAcross, x first: a
     * bit for each of the map's four layers (Foliage). Empty without any.
     */
    std::vector<uint8_t> foliage;
};

/** How high and how light the ground is, anywhere on it. */
class GroundGrid {
public:
    /** Of no ground. */
    GroundGrid() = default;
    /** Of a terrain, which it doesn't need after. */
    explicit GroundGrid(const Terrain &terrain);

    /** The height at a place in the world: between the four corners of its cell; 0 off the ground. */
    float height(float x, float z) const { return at(_heights, x, z); }
    /** The light there, as its vertices' colours have it: 1 is their brightest. */
    float light(float x, float z) const { return at(_lights, x, z); }

private:
    float at(const std::vector<float> &points, float x, float z) const;

    float _cell = 1;
    int _across = 0; // points, either way; the middle one is at 0, 0
    std::vector<float> _heights;
    std::vector<float> _lights;
};

/** Reads a "tern" chunk. */
Error readTerrain(const UcfbChunk &chunk, Terrain &out);

} // namespace reluva::zero
