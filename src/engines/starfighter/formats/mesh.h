// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/starfighter/formats/geometry.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::starfighter {

/**
 * A mesh (.msh, "MESH 2.0", or 1.2 in text) of a model
 * (docs/engines/starfighter/formats/msh.md).
 */
struct Mesh {
    /** What's drawn with one material. */
    struct Part {
        /** A place on a picture; whole pictures repeat past 0 to 1, v downwards. */
        struct TexturePoint {
            float u = 0;
            float v = 0;
        };
        std::string material; ///< the .mtl's file name
        std::vector<Vector> points;
        std::vector<std::array<uint8_t, 4>> colors; ///< R G B A for each point, or none
        std::vector<Vector> normals;                ///< for each point, or none
        /** For each set of texture coordinates, one for each point. */
        std::vector<std::vector<TexturePoint>> textures;
        std::vector<std::array<uint16_t, 3>> triangles; ///< each corner an index of `points`
    };
    std::vector<Part> parts;
};

/** Fails if it isn't one, is damaged, or has more after its end. */
Error readMesh(std::span<const uint8_t> data, Mesh &out);

} // namespace reluva::starfighter
