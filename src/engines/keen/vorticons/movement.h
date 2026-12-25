// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// How things move in a level and on the map: against walls, and with the
// view behind. See docs/engines/keen/systems/vorticons-steps.md.

#include "engines/keen/vorticons/level.h"
#include "engines/keen/vorticons/objects.h"

#include <functional>

namespace reluva::keen::vorticons {

/** Whether an object at tile (x, y) meets a wall there with one of its sides. */
using WallTest = std::function<bool(int x, int y, Side side)>;

/** Moves an object's box by its move, which is cut short at the first wall. Gives the Sides that met one. */
unsigned moveToWall(Object &o, const WallTest &wall);

/** The part of a level or the map that's seen, by its top left. */
struct View {
    /** How near to the map's left and top it comes. */
    static constexpr int32_t kEdge = 2 * kTile;

    int32_t x = 0;
    int32_t y = 0;
    // How far it goes.
    int32_t right = 0;
    int32_t bottom = 0;

    /** Has it end where a level does. */
    void setLevel(const Level &level);
    /** Goes along with Keen, once he's near a side. */
    void follow(const Object &keen);
};

} // namespace reluva::keen::vorticons
