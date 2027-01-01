// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/maps.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <vector>

namespace reluva::gamepp {

/** A cell of a PassabilityMap: its column and row. */
using Cell = std::array<int32_t, 2>;

/** How hard each kind of ground is for a unit; 0 where it can't go. */
using GroundWeights = std::span<const float, 10>;

/** The middle of a cell, on the level. */
std::array<float, 3> middleOf(const PassabilityMap &map, Cell cell);

/**
 * Finds units' ways over a landscape: from region to region, and from cell
 * to cell as far as the next one
 * (docs/engines/gamepp/systems/movement.md).
 */
class Routes {
public:
    /** @param map Outlives this. */
    explicit Routes(const PassabilityMap &map);

    const PassabilityMap &map() const { return _map; }
    /** The region a cell is in; 0, nowhere, off the map. */
    uint16_t regionOf(Cell cell) const;
    float weightOf(Cell cell, GroundWeights weights) const;
    uint32_t kindOf(uint16_t region) const { return _map.regions[region].kind; }
    std::span<const uint16_t> beside(uint16_t region) const { return _beside[region]; }

    /** The regions to go through from one to another, that one last; only the first where there's no way. */
    std::vector<uint16_t> between(uint16_t from, uint16_t to, GroundWeights weights) const;
    /** The first cell that's open on the straight way back from one to another. */
    std::optional<Cell> nearestOpen(Cell from, Cell to, GroundWeights weights) const;
    /** Whether the straight way between two cells is all as hard. */
    bool isStraight(Cell from, Cell to, GroundWeights weights) const;
    struct Path {
        std::vector<Cell> cells; ///< Both ends too; none if there's no way, or they're too far apart.
        Cell side{};             ///< The best to go to first along a row or a column.
    };
    /** The best way from cell to cell, looked for in a square round the two. */
    Path path(Cell from, Cell to, GroundWeights weights) const;

private:
    const PassabilityMap &_map;
    std::vector<std::vector<uint16_t>> _beside; ///< The regions next to each.
};

} // namespace reluva::gamepp
