// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's levels (GAMEMAPS). See
// docs/engines/keen/formats/galaxy-levels.md.

#include "common/types.h"
#include "engines/keen/galaxy/program.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::keen::galaxy {

/** A level: a tile at each place in two layers, and what starts there or where it leads. */
struct Map {
    int number = 0;
    std::string name; ///< Its author's name for it; what the player sees is in the program.
    int width = 0;    ///< In tiles, as its height.
    int height = 0;
    std::vector<uint16_t> back;  ///< Row by row; each a number in Graphics::tiles.
    std::vector<uint16_t> front; ///< In Graphics::maskedTiles; 0 for none.
    std::vector<uint16_t> info;
};

/** Reads every level that the program lists. */
Error readMaps(std::span<const uint8_t> file, const Program &program, std::vector<Map> &out);

/**
 * Unpacks words packed as they are here before their runs are: copies of
 * earlier ones, after "Carmack".
 * @return An error too if they don't end where `packed` does.
 */
Error uncarmack(std::span<const uint8_t> packed, std::vector<uint8_t> &out);

} // namespace reluva::keen::galaxy
