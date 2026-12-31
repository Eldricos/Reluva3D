// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/simfarm/formats/pictures.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::simfarm {

constexpr int kFarmTiles = 96; // each way
constexpr int kFarmCrops = 16; // loaded at a time

/** A farm: a scenario (`.SSM`) or a saved game (`.SFM`) (docs/engines/simfarm/formats/farm.md). */
struct Farm {
    /** One tile of the land. */
    struct Cell {
        uint16_t ground = 0; // a tile of the program's WTILE, or of a crop's from kFirstCropTile
        uint16_t object = 0; // what stands on it: 0, or a picture's number
    };
    std::array<std::string, kFarmCrops> crops; // their files' names
    std::vector<Cell> cells;                   // a row at a time from the top

    const Cell &at(int x, int y) const { return cells[size_t(y) * kFarmTiles + size_t(x)]; }
};

Error readFarm(std::span<const uint8_t> file, Farm &out);

/**
 * The whole farm as the *Edit* window draws it, 1,536 dots each way.
 * @param tiles The program's WTILE.
 * @param stages The growing pictures (Crop::stages) of the farm's crops, in
 * order; an empty one is left black.
 */
Error drawFarm(const Farm &farm, const Picture &tiles, const std::array<Picture, kFarmCrops> &stages, Picture &out);

/**
 * The land as the *Map* window's first view draws it, two dots each way to
 * a tile, without what the window adds.
 * @param dots The archive's `far_mapc.mbm`.
 */
Error drawOverview(const Farm &farm, std::span<const uint8_t> dots, Picture &out);

} // namespace reluva::simfarm
