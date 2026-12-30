// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Where in an area a creature can run to, by the same tests as the
// player's steps (systems/moving.md): for the gate's "every room reached".

#include <array>
#include <cstddef>
#include <vector>

namespace reluva::odyssey {

class Area;

/** What a walk from one place reaches. */
struct Reach {
    std::vector<bool> rooms; ///< By the index of Area::rooms(): stood in.
    size_t places = 0;       ///< Places stood on, `spacing` apart.
};

/**
 * Every place reached from `start` by steps of `spacing` metres along x
 * and y, each onto ground and through no door or placeable as the doors
 * stand now, and the rooms they lie in.
 */
Reach reach(const Area &area, const std::array<float, 3> &start, float spacing = 0.5f);

} // namespace reluva::odyssey
