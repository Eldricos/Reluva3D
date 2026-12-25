// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 1 to 3's levels (LEVEL??). See
// docs/engines/keen/formats/vorticons-levels.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::keen::vorticons {

/** A level: the tile at each place, and what starts there. */
struct Level {
    int width = 0; ///< In tiles, as its height.
    int height = 0;
    std::vector<uint16_t> tiles;   ///< Row by row; each a number in Graphics::tiles.
    std::vector<uint16_t> objects; ///< As many: a creature's number, a level's on the map, or 0.
};

/** Reads one, and checks that its file ends where it does. */
Error readLevel(std::span<const uint8_t> file, Level &out);

} // namespace reluva::keen::vorticons
