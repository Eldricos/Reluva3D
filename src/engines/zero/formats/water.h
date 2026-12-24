// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/config.h"

#include <array>
#include <string>

namespace reluva::zero {

/**
 * How a map's water looks, from the `Water` effect of its "fx__" chunk
 * (docs/engines/zero/games/swbf/formats/water.md). Speeds are a second,
 * and like the tiles, along u and v.
 */
struct WaterLook {
    std::string texture;                    ///< Empty where nothing says.
    std::array<float, 2> tiles{1, 1};       ///< How many times it goes in a unit of the water (Water::units).
    std::array<float, 2> speed{};           ///< In units.
    std::array<float, 4> color{1, 1, 1, 1}; ///< RGBA, what the texture is multiplied by.

    std::string glints; ///< The name of the pictures of where it glints, less their numbers.
    int glintCount = 0; ///< How many of them, from 0.
    float glintsPerSecond = 0;
    std::array<float, 2> glintTiles{1, 1}; ///< In a unit.
    std::array<float, 2> glintSpeed{};     ///< In units.
};

/** Reads it from a map's effects; as it is without them if there's no water in them. */
WaterLook readWaterLook(const ConfigItem &effects);

} // namespace reluva::zero
