// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/config.h"
#include "engines/zero/formats/terrain.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <vector>

namespace reluva::zero {

/** One of the plants a layer of what grows is made of. */
struct FoliageKind {
    uint32_t model = 0; ///< Its name, hashed.
    uint32_t patch = 0; ///< For a patch of grass or leaves, its class's name, hashed; else 0.
    float distance = 0; ///< How far off it's still seen.
    float weight = 1;   ///< How often it's the one, next to the layer's others.
    float scale = 1;
    float variation = 0; ///< How much darker one may be, 1 being all.
    float upright = 0;   ///< 0: it stands away from the ground's slope; 1: straight up.
};

/** A layer of what grows: which cells it's on, the terrain says (Terrain::foliage). */
struct FoliageLayer {
    int every = 1; ///< It's on every so many cells, either way.
    int count = 1; ///< How many plants to a cell.
    std::vector<FoliageKind> kinds;
};

/** The layers in a "prp_" chunk's settings, by number (docs/engines/zero/games/swbf/formats/terrain.md). */
std::vector<FoliageLayer> readFoliageLayers(const ConfigItem &config);

/** A plant. */
struct Plant {
    size_t layer = 0;
    size_t kind = 0; ///< Of the layer's.
    float x = 0;     ///< In the world.
    float z = 0;
    float turn = 0;           ///< About y, in radians.
    gfx::Vec3 color{1, 1, 1}; ///< Its picture's is multiplied by this.
};

/** What grows where, the same each time. */
std::vector<Plant> placePlants(const std::vector<uint8_t> &cells, const std::vector<FoliageLayer> &layers);

} // namespace reluva::zero
