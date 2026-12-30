// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A `.geo` file: a mission's ground, a grid of terrain tiles
 * (docs/engines/surfacethunder/formats/geo.md).
 */
struct Grid {
    /** One tile. */
    struct Tile {
        uint16_t kind = 0;     ///< into the program's table of 45 terrain models, the word's low 12 bits
        uint8_t turn = 0;      ///< quarter turns, 0 to 3, the way headings go (0x43bcc0)
        bool mirrored = false; ///< x mirrored after the turn, bit 14 (0x43bd4b)
        float height = 0;      ///< -3 in every file; the game never reads it
    };
    int w = 0;
    int h = 0;
    std::vector<Tile> tiles; ///< w * h, a row at a time, row 0 the +z edge
};

/** Reads a `.geo` file. */
Error parseGrid(const std::vector<uint8_t> &bytes, Grid &out);

/**
 * A `.gmb` file: a mission's map, the things placed in it, or one of the
 * `BShip*` libraries of templates they're placed from
 * (docs/engines/surfacethunder/formats/gmb.md). Both are lists of
 * records; a map's are grouped by the record that places each thing, a
 * library's by the record that starts each template.
 */
struct MapFile {
    /** A record as stored: its kind and the bytes after its length. */
    struct Record {
        uint32_t kind = 0;
        std::vector<uint8_t> data;
    };

    /** What a thing placed is. */
    enum class Sort : uint32_t { kWaypoint = 0, kShip = 1, kStatic = 2, kTrigger = 3 };

    /** A thing placed, from its kind 1 record to the next. */
    struct Placement {
        std::array<float, 3> position{}; ///< x, y, z: y up
        uint32_t sort = 0;               ///< a Sort; others not seen
        uint32_t templateId = 0;         ///< in the library of its sort
        uint32_t group = 0; ///< shared by things that go together: a path's waypoints, a gate and its triggers
        uint32_t id = 0;    ///< unique in the file
        std::optional<float> heading;            ///< degrees
        std::string script;                      ///< what it runs: a `.gle` in ai.mgf, named without its ending
        std::string model;                       ///< a `.npf` in Objects.mgf
        std::optional<std::array<float, 2>> box; ///< a trigger's size in x and z
        std::optional<uint32_t> order;           ///< a waypoint's place along its path
        std::vector<Record> records;             ///< all after the first, these among them
    };

    /** A library's template, from its kind 14 record to the next. */
    struct Template {
        uint32_t id = 0;
        std::string script; ///< as a Placement's
        std::string model;
        std::vector<Record> records; ///< all after the first
    };

    std::vector<uint32_t> counts; ///< the header's numbers after the records' count, from +0x18 (gmb.md)
    std::string script;           ///< a `.slg` the header names, in one map
    std::vector<Record> records;
    std::vector<Placement> placements;
    std::vector<Template> templates;
};

/** Reads a `.gmb` file. Fails on another mark or version, or records past its end. */
Error parseMap(const std::vector<uint8_t> &bytes, MapFile &out);

} // namespace reluva::surfacethunder
