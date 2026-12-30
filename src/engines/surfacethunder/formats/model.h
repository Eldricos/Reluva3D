// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/surfacethunder/formats/picture.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::surfacethunder {

/**
 * A `.npf` model: objects of triangles, and the materials they're drawn
 * with, each with a texture (docs/engines/surfacethunder/formats/npf.md).
 * Positions are the game's own units and axes: y up.
 */
struct Model {
    using Vec3 = std::array<float, 3>;

    /** A corner of an object's triangles. */
    struct Vertex {
        Vec3 position;
        Vec3 normal;
    };

    /** A triangle. */
    struct Face {
        uint32_t flags = 0;                ///< 0, or 0x200 on some
        uint32_t material = 0;             ///< into Model::materials
        std::array<uint32_t, 3> corners{}; ///< into Object::vertices
        std::array<uint32_t, 3> uvs{};     ///< into Object::uvs, with a textured material
        Vec3 normal{};
    };

    /** A part: a hull, a turret, or a helper with points and no faces. */
    struct Object {
        std::string name;
        uint32_t flags = 0; ///< 0x84000: no data; 0x800: `position` places it
        int32_t kind = 0;   ///< what it's for to the game: 0 most, 1 the turrets
        Vec3 boundsMin{};
        Vec3 boundsMax{};
        Vec3 position{};
        std::array<int32_t, 4> links{}; ///< other objects by number, -1 none; the third and fourth the next and last
        std::vector<Vertex> vertices;
        std::vector<std::array<float, 2>> uvs; ///< in texels times 65536, of the face's texture
        std::vector<Face> faces;
    };

    /** How faces are drawn. */
    struct Material {
        uint32_t flags = 0; ///< 0x400 with a texture
        bool textured = false;
        Picture texture;
    };

    Vec3 boundsMin{};
    Vec3 boundsMax{};
    std::vector<Object> objects;
    std::vector<Material> materials;
};

/** Reads a `.npf` file. Fails on a version not seen or a part out of range. */
Error parseModel(const std::vector<uint8_t> &bytes, Model &out);

} // namespace reluva::surfacethunder
