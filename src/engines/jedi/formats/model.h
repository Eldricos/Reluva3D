// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/text.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/** How a polygon is coloured in. */
enum class Shading {
    kFlat,
    kVertices, // only its corners, as dots
    kTexture,
    kGouraud,
    kGouraudTexture,
    kPlane, // the texture as a floor or ceiling has it
};

/** An object built of polygons (.3do; docs/engines/jedi/games/darkforces/formats/3do.md). */
struct Model {
    struct Vertex {
        Fixed x = 0;
        Fixed y = 0; // down
        Fixed z = 0;
    };

    /** A place on a texture, both ways from 0 up to 1. */
    struct TexturePoint {
        Fixed u = 0;
        Fixed v = 0;
    };

    struct Polygon {
        int corners = 0; // 3 or 4
        std::array<int, 4> vertices{};
        /** In Part::texturePoints; used when textured. */
        std::array<int, 4> texturePoints{};
        int color = 0;
        Shading shading = Shading::kFlat;
        bool textured = false; // has texturePoints
    };

    struct Part {
        std::string name; // with its quotes
        int texture = -1; // in Model::textures; -1 for none
        std::vector<Vertex> vertices;
        std::vector<TexturePoint> texturePoints;
        std::vector<Polygon> polygons;
    };

    std::string name;
    std::vector<std::string> textures; // file names; empty for "<NoTexture>"
    std::vector<Part> parts;
};

Error parseModel(const std::vector<uint8_t> &data, Model &out);

/** The way something moves, by frames (.vue; docs/engines/jedi/games/darkforces/formats/vue.md). */
struct Vue {
    /** An object placed and turned for one frame. */
    struct Transform {
        std::string name; // with its quotes
        /** Three rows of three, as the file gives them. */
        std::array<Fixed, 9> turn{};
        /** The file's own order: across, along and up. */
        std::array<Fixed, 3> place{};
    };

    /** The camera's eight numbers for one frame. */
    using Camera = std::array<float, 8>;

    std::vector<Transform> transforms;
    std::vector<Camera> cameras;
};

/** Lines of any other kind are passed over, as in the game. */
Error parseVue(const std::vector<uint8_t> &data, Vue &out);

} // namespace reluva::jedi
