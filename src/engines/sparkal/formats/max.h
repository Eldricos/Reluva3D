// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::sparkal {

/** A point of a model, each axis in 16.16 fixed point. */
struct MaxPoint {
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
};

/** A texture coordinate, each axis in 16.16 fixed point. */
struct MaxUv {
    int32_t u = 0;
    int32_t v = 0;
};

/**
 * One face of a model (docs/engines/sparkal/games/streets/formats/max.md).
 * The fields kept as numbers aren't all understood: the page says which
 * are.
 */
struct MaxFace {
    uint16_t flags = 0;
    uint16_t light = 0;   // 1 on lights, 0 on everything else
    uint32_t unknown = 0; // the u32 at +14
    uint8_t type = 0;     // how it's drawn: 15 flat, 13 textured, 18 from an atlas...
    uint8_t colour = 0;   // the palette's colour, or the texture, by type
    uint8_t atlas = 0;
    std::vector<uint16_t> points; // into the object's points; never 0
    std::vector<MaxUv> uvs;       // one for each point
};

/** One model of a `.MAX` file. */
struct MaxObject {
    uint32_t id = 0;              // the number the game knows it by
    std::string name;             // its name in the file's table, as PO210
    std::string label;            // the name in the object itself, as Object01
    int32_t radius = 0;           // 16.16, as the points
    std::vector<MaxPoint> points; // no face uses the first
    std::vector<MaxFace> faces;
};

/**
 * A Maxis composite mesh, `.MAX`: SimCopter's models, and Streets of
 * SimCity's in geo/SIM3D1-3.MAX. A directory of sections; a palette
 * (CMAP); and the models (GEOM), each its points and its faces.
 */
class MaxFile {
public:
    /** Reads a `.MAX` file. */
    Error open(const std::filesystem::path &path);
    /** Reads a file from its bytes; every object and face must end where its size says. */
    Error read(const std::vector<uint8_t> &bytes);

    /** The name the file's table gives the whole, as sim3d1. */
    const std::string &name() const { return _name; }
    /** The 256 colours of its CMAP. */
    const std::array<Color, 256> &palette() const { return _palette; }
    /** Its models, in the file's order. */
    const std::vector<MaxObject> &objects() const { return _objects; }
    /** The model with `id`, or null. */
    const MaxObject *find(uint32_t id) const;

private:
    std::string _name;
    std::array<Color, 256> _palette{};
    std::vector<MaxObject> _objects;
};

} // namespace reluva::sparkal
