// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/lithtech/formats/reader.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::lithtech {

/** A corner shared by a model's triangles. */
struct ModelVertex {
    Vec3 at{}; // in its node's own space
    Vec3 normal{};
    uint8_t node = 0;
    std::array<uint16_t, 2> joins{}; // of one for a simpler shape: the two it stands for
};

/** One of a model's triangles. */
struct ModelTriangle {
    std::array<std::array<float, 2>, 3> uv{}; // of the skin's size
    std::array<uint16_t, 3> corners{};
};

/** One of the parts that move on their own, each fixed to its parent. */
struct ModelNode {
    std::string name;
    int parent = -1;             // one before it in the list; -1 for the first
    uint8_t flags = 0;           // not known
    std::vector<uint16_t> moved; // the vertices that animations move one by one
};

/** Where a node is, from its parent. */
struct NodePose {
    Vec3 at{};
    std::array<float, 4> turn{0, 0, 0, 1}; // a rotation: x, y, z, w
};

/** What an animation does with a node. */
struct NodeTrack {
    std::vector<NodePose> poses; // one a key
    std::vector<uint8_t> moved;  // the moved vertices' places, 3 bytes each, key after key
    Vec3 scale{};                // turns those bytes, times this
    Vec3 offset{};               // and plus this, into the node's space
};

/** One of a model's animations. */
struct ModelAnimation {
    std::string name;
    uint32_t length = 0;          // milliseconds: its last key's time
    std::vector<uint32_t> keys;   // milliseconds
    std::vector<NodeTrack> nodes; // one a node
    Vec3 size{};                  // half the box the game gives it
};

/** A model (.ABC, docs/engines/lithtech/games/mgm2/formats/abc.md). */
struct Model {
    std::string command;               // a console command, or empty
    std::vector<ModelVertex> vertices; // the whole shape's, then those only simpler shapes use
    size_t wholeVertices = 0;
    std::vector<uint16_t> simpler; // how many of the others each simpler shape has
    std::vector<ModelTriangle> triangles;
    std::vector<ModelNode> nodes;
    std::vector<ModelAnimation> animations;
};

/** Reads a model; fails if any section has too much or too little in it, or points outside itself. */
Error readModel(const std::vector<uint8_t> &data, Model &out);

/** Where a vertex is, and its normal, with the model posed. */
struct PosedVertex {
    Vec3 at{};
    Vec3 normal{};
};

/**
 * The model's vertices at a time of an animation, which goes round. Between
 * two keys they're blended evenly.
 */
std::vector<PosedVertex> poseModel(const Model &model, size_t animation, uint32_t milliseconds);

} // namespace reluva::lithtech
