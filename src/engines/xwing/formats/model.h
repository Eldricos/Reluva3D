// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::xwing {

/** A 3D model (`.OPT`, docs/engines/xwing/games/xwa/formats/opt.md). */
struct Model {
    struct Vec3 {
        float x = 0;
        float y = 0;
        float z = 0;
    };
    struct Vec2 {
        float u = 0;
        float v = 0;
    };
    /** 16 shades of 256 colours, darkest first, each 5, 6 and 5 bits; 8 is the plain one. */
    using Palette = std::array<uint16_t, size_t(16) * 256>;
    struct Texture {
        std::string name;
        int w = 0;
        int h = 0;
        size_t palette = 0;
        /** The full-size picture; the smaller ones that follow it are left out. */
        std::vector<uint8_t> pixels;
        /** How opaque each pixel is; empty for a solid texture. */
        std::vector<uint8_t> alpha;
    };
    /** A triangle, or a quad. A corner's numbers are the mesh's, or -1. */
    struct Face {
        int corners = 0;
        std::array<int, 4> vertices{};
        std::array<int, 4> texVertices{};
        std::array<int, 4> normals{};
        Vec3 normal;
    };
    struct FaceGroup {
        /** The texture for each of the model's markings (a squadron's colours); empty for none. */
        std::vector<size_t> textures;
        std::vector<Face> faces;
    };
    /** One of a mesh's shapes, the most detailed first. */
    struct Detail {
        /** Used down to this size: the smaller, the further away; 0 however far. */
        float limit = 0;
        std::vector<FaceGroup> groups;
    };
    struct Hardpoint {
        int type = 0;
        Vec3 at;
    };
    struct Mesh {
        std::vector<Vec3> vertices;
        std::vector<Vec2> texVertices;
        std::vector<Vec3> normals;
        std::vector<Detail> details;
        /** What part of the ship it is, by number. */
        int type = 0;
        std::vector<Hardpoint> hardpoints;
        int engineGlows = 0;
    };

    std::vector<Palette> palettes;
    std::vector<Texture> textures;
    std::vector<Mesh> meshes;
    /** Faces left out for naming a vertex their mesh hasn't, and textures named that aren't there. */
    ///@{
    int badFaces = 0;
    int missingTextures = 0;
    ///@}
};

/** Reads a model; an error, with `out` empty, if it's damaged. */
Error parseModel(const std::vector<uint8_t> &data, Model &out);

} // namespace reluva::xwing
