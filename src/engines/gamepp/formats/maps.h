// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reluva::gamepp {

/** The smallest and largest x, y and z a map covers. */
struct MapBounds {
    std::array<float, 3> least{};
    std::array<float, 3> most{};
};

/** The ground's heights (.hmp), as docs/engines/gamepp/formats/maps.md describes; the others too. */
struct HeightMap {
    uint32_t width = 0;
    uint32_t depth = 0;
    MapBounds bounds;
    std::vector<uint16_t> heights; ///< By rows along x, 0 at bounds.least and 65536 at bounds.most.

    float step() const { return (bounds.most[1] - bounds.least[1]) / 65536; }

    /** The height at a point of the grid. */
    float at(uint32_t x, uint32_t z) const { return bounds.least[1] + step() * float(heights[size_t(z) * width + x]); }
};

/** Which way the ground faces (.gmp). */
struct GradeMap {
    struct Grade {
        uint16_t up = 0;       ///< How much of the ground's normal points up: 16384 on the level.
        uint16_t downhill = 0; ///< The way down, in 65536ths of a turn from -z towards +x.
    };
    uint32_t width = 0;
    uint32_t depth = 0;
    MapBounds bounds;
    std::vector<Grade> grades; ///< By rows along x.
};

/** What can be seen from each cell of a landscape (.vmp). */
struct VisibleMap {
    /** Cells seen one after another in a row. */
    struct Run {
        uint8_t row = 0;
        uint8_t first = 0;
        uint8_t count = 0;
    };
    uint32_t width = 0;
    uint32_t depth = 0;
    std::array<float, 2> least{}; ///< x and z.
    std::array<float, 2> most{};
    std::vector<uint8_t> runs;   ///< The cells' views, packed.
    std::vector<uint32_t> views; ///< Where in `runs` each cell's starts, by rows along x.

    /** The rows and columns of a view, the cell itself in the middle: 9 or 15. */
    uint32_t size = 0;
    /** What's seen from a cell. */
    std::vector<Run> view(uint32_t cell) const;
};

/**
 * Where units can go (.foc): a grid of cells, joined in rectangles alike
 * all over. It's larger than most land: the cells past `most` are unused.
 */
struct PassabilityMap {
    static constexpr uint32_t kSize = 192; ///< Cells along each side.
    static constexpr float kCellSize = 10; ///< A cell's side, in the land's units.
    struct Region {
        uint16_t x = 0; ///< The cell in its middle.
        uint16_t z = 0;
        uint16_t width = 0;
        uint16_t depth = 0;
        uint16_t kind = 0; ///< 0 to 9: 0 nowhere, 1 steep ground, 2 level *(inferred)*.
    };
    std::array<float, 2> least{}; ///< x and z.
    std::array<float, 2> most{};
    std::vector<uint16_t> cells; ///< The region each is in, by rows along x.
    std::vector<Region> regions;
};

/** Read a map; they fail, saying how, on one that doesn't fit together. */
///@{
Error readHeightMap(std::span<const uint8_t> data, HeightMap &out);
Error readGradeMap(std::span<const uint8_t> data, GradeMap &out);
Error readVisibleMap(std::span<const uint8_t> data, VisibleMap &out);
Error readPassabilityMap(std::span<const uint8_t> data, PassabilityMap &out);
///@}

} // namespace reluva::gamepp
