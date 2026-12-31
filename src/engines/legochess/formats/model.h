// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/legochess/formats/fields.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::legochess {

/** A part's place in a model or in a frame of an animation: a node of a tree, after its parent's. */
struct Node {
    /** The bytes a node takes, in a .msh and an .ani. */
    static constexpr size_t kSize = 60;
    static constexpr uint32_t kNone = 0xffffffff;

    uint32_t part = 0;
    uint32_t child = kNone; // the first node placed after this one
    uint32_t next = kNone;  // the next node with the same parent
    std::array<gfx::Vec3, 3> axes{};
    gfx::Vec3 position{};

    /** Reads the node at `offset`. */
    static Node read(Fields &fields, size_t offset);
    /** Its place after its parent's, for a point as a column. */
    gfx::Mat4 matrix() const;
};

/** A sphere round everything drawn. */
struct Sphere {
    gfx::Vec3 center{};
    float radius = 0;
};

/**
 * Every part's place, by part number, from a tree of nodes starting at the
 * first. Fails if the tree names a node or a part that isn't there, or
 * comes back to a node.
 */
Error placeParts(const std::vector<Node> &nodes, size_t parts, std::vector<gfx::Mat4> &out);

/**
 * A .msh: a model's shape, in parts moved each on its own
 * (docs/engines/legochess/formats/msh.md). Y points down.
 */
struct Mesh {
    struct Face {
        std::array<uint32_t, 3> vertices{}; // from the part's first vertex
        uint32_t normal = 0;
        uint32_t smoothing = 0; // faces with a bit in common are lit as one round surface
    };
    struct Part {
        uint32_t firstVertex = 0;
        uint32_t vertexCount = 0;
        uint32_t firstFace = 0;
        uint32_t faceCount = 0;
    };

    /** Whether it's a tree of parts; otherwise it's one part, with one node that leaves it where it is. */
    bool jointed = false;
    std::vector<gfx::Vec3> vertices;
    std::vector<Face> faces;
    std::vector<Part> parts;
    std::vector<Node> nodes;
    Sphere bounds;

    /** Reads the file, checking every offset, count and index in it. */
    Error parse(const std::vector<uint8_t> &data);
};

/** How a face is drawn: its texture, how that's blended, and where each corner is on it. */
struct FaceSurface {
    /** The bytes a surface takes, in an .fmp and a .mod. */
    static constexpr size_t kSize = 32;
    static constexpr uint32_t kNoTexture = 0xffffffff;

    /** The bits of `flags` that are known (docs/engines/legochess/formats/fmp.md). */
    ///@{
    static constexpr uint32_t kMaterialMask = 0x1ff;
    static constexpr uint32_t kSorted = 0x400;    // drawn after the rest, the farthest first
    static constexpr uint32_t kColorKey = 0x1000; // the page's key colour is left out
    static constexpr uint32_t kUntextured = 0x2000;
    static constexpr uint32_t kMaterial = 0x4000; // the light is coloured by a material
    static constexpr uint32_t kBlended = 0x8000;  // by the page's alpha
    ///@}

    uint32_t texture = kNoTexture;
    uint32_t flags = 0;
    std::array<std::array<float, 2>, 3> uv{};

    /** Reads the surface at `offset`. */
    static FaceSurface read(Fields &fields, size_t offset);
};

/** An .fmp: a model's faces' looks, one for each face of its .msh (docs/engines/legochess/formats/fmp.md). */
struct FaceMap {
    std::vector<gfx::Vec3> materials; // each a colour, 0 to 1, that the light is multiplied by
    std::vector<FaceSurface> faces;

    /** Reads the file, which must be for `faceCount` faces. */
    Error parse(const std::vector<uint8_t> &data, size_t faceCount);
};

} // namespace reluva::legochess
