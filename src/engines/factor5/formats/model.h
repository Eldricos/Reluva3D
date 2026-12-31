// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** A point or direction in a model's space. */
using Vector = std::array<float, 3>;

/** One of the models in a `_HOB` file (docs/engines/factor5/games/rogue/formats/hob.md). */
struct Model {
    /** A face, of three or four corners. */
    struct Face {
        uint32_t flags = 0;
        int material = 0; // in the `_HMT` file of the same name
        int corners = 3;
        bool textured = false;
        std::array<uint16_t, 4> vertices{};
        std::array<uint16_t, 4> normals{}; // the same one for every corner of a flat face
        bool hasNormals = false;
        std::array<std::array<uint8_t, 4>, 4> colors{}; // red, green, blue, alpha
        std::array<std::array<int16_t, 2>, 4> uv{};     // across the texture, and up from its bottom
    };
    struct Mesh {
        std::string name;                             // empty for one the file doesn't name
        std::vector<std::array<int16_t, 3>> vertices; // kVertexUnits to one of the model's
        std::vector<std::array<int16_t, 3>> normals;
        std::vector<Face> faces;
    };
    /** A part that moves on its own, with the ones that hang from it. */
    struct Node {
        std::string name;
        uint32_t flags = 0;
        int parent = -1;
        Vector pivot{}; // the point it's scaled and turned about
        Vector scale{};
        std::array<float, 4> rotation{}; // a quaternion: w, x, y, z
        Vector shift{};                  // moved by, after that
        std::vector<Mesh> meshes;
    };
    /** A place on the model and which way it faces: where a gun fires from, for one. */
    struct Point {
        std::string name; // several may share one
        Vector position{};
        Vector direction{};
        Vector up{};
    };
    std::string name;
    Vector low{};
    Vector high{};
    std::vector<Node> nodes;
    std::vector<Point> points;
};

/** How a model's numbers are scaled. */
///@{
constexpr float kVertexUnits = 256;
constexpr float kUvWhole = 4096; // the whole of a texture, whatever its size
///@}

/** Reads every model in a `_HOB` file; some files have none. */
Error parseModels(std::span<const uint8_t> data, std::vector<Model> &out);

/** A point in a node's space, in its model's: moved by the node and every one it hangs from. */
Vector placeInModel(const Model &model, int node, Vector point);

/** The sizes of a file's records, for the tests that build one. */
///@{
constexpr size_t kModelHeaderSize = 116;
constexpr size_t kModelNodeSize = 132;
constexpr size_t kModelMeshSize = 96;
constexpr size_t kModelPointSize = 36;
///@}

} // namespace reluva::factor5
