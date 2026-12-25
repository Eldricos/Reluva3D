// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/ucfb.h"
#include "graphics/gfx3d.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** A "coll" chunk: the faces of a model that things bump into, in the model's space. */
struct CollisionMesh {
    std::string name;
    std::string bone; ///< What it goes along with; at the model's own place in every file.
    std::vector<gfx::Vec3> points;
    /** Flat and convex, each the indexes of its corners in order. */
    std::vector<std::vector<uint16_t>> faces;
};

/** Reads a "coll" chunk (docs/engines/zero/games/swbf/formats/collision.md). */
Error readCollisionMesh(const UcfbChunk &chunk, CollisionMesh &out);

/** A simple shape things bump into. */
struct CollisionShape {
    enum class Kind : uint8_t { kSphere, kCylinder, kBox };
    std::string name;
    std::string bone; ///< What it's fixed to.
    Kind kind = Kind::kSphere;
    gfx::Mat4 place{}; ///< In the bone's space.
    /**
     * A sphere's radius; a cylinder's radius, then half its height along its
     * second axis; half a box's size along each of its axes.
     */
    gfx::Vec3 size{};
};

/** Reads a "prim" chunk: a model's shapes, and the model's name. */
Error readCollisionShapes(const UcfbChunk &chunk, std::string &model, std::vector<CollisionShape> &out);

} // namespace reluva::zero
