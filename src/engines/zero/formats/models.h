// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/ucfb.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::zero {

/** A transform as the files keep it: 12 floats from `at`, three rows of a turn, then a move. */
gfx::Mat4 readTransform(const UcfbChunk &chunk, size_t at);

/** A bone, and where it stands at rest. */
struct Bone {
    std::string name;
    int parent = -1;   ///< Its index; the root has none.
    gfx::Mat4 local{}; ///< From its own space to its parent's.
};

/** A "skel" chunk: the bones of the model of the same name. */
struct Skeleton {
    std::string name;
    std::vector<Bone> bones;

    /** The bone with this name, any case; -1 without one. */
    int find(const std::string &bone) const;
    /**
     * Each bone's transform to the model's space, given each to its
     * parent's. Some skeletons have a bone before its parent.
     */
    std::vector<gfx::Mat4> pose(const std::vector<gfx::Mat4> &locals) const;
    /** The same, at rest. */
    std::vector<gfx::Mat4> restPose() const;
};

/** Reads a "skel" chunk. */
Error readSkeleton(const UcfbChunk &chunk, Skeleton &out);

/** A bit of a material's flags (ModelSegment::flags). */
///@{
constexpr uint32_t kMaterialLit = 0x1;
constexpr uint32_t kMaterialCutOut = 0x2;
constexpr uint32_t kMaterialTranslucent = 0x4;
constexpr uint32_t kMaterialShiny = 0x20;
constexpr uint32_t kMaterialLightBaked = 0x40;
constexpr uint32_t kMaterialAdditive = 0x80;
constexpr uint32_t kMaterialScrolls = 0x400;
///@}

/** A model's vertex. */
struct ModelVertex {
    gfx::Vec3 position{};
    gfx::Vec3 normal{};
    std::array<float, 2> uv{};
    std::array<uint8_t, 4> color{255, 255, 255, 255}; ///< RGBA.
    std::array<uint8_t, 3> bones{};                   ///< Indexes in the segment's boneMap.
    std::array<float, 3> weights{1, 0, 0};
};

/** A part of a model, all of one material. */
struct ModelSegment {
    std::string material; ///< The kind of shading: "Normal", "Bump"...
    uint32_t flags = 0;   ///< kMaterial... bits, and others not known.
    /**
     * With kMaterialScrolls, how far its picture moves in a second along u
     * and v (floats' bits); with kMaterialShiny, how sharp its shine is, and
     * the shine's colour (blue in the lowest byte).
     */
    std::array<uint32_t, 2> settings{};
    std::array<std::string, 4> textures; ///< By place: the picture first, then a bump map.
    bool lightBaked = false;             ///< Its vertices' colours are its light, in place of the scene's.
    bool tinted = false;                 ///< Its vertices' colours multiply its picture.
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices; ///< Three a triangle.
    /** The bone it's fixed to, its vertices in that bone's space; empty when it bends. */
    std::string bone;
    /** The skeleton's bones its vertices go by, when it bends. */
    std::vector<uint8_t> boneMap;
    /**
     * When it bends, whether its vertices each go by up to three bones, by
     * weight, and are in the model's space; else each goes by its first
     * bone, and is in that bone's.
     */
    bool weighted = false;
};

/** A "modl" chunk. */
struct Model {
    std::string name;
    std::vector<ModelSegment> segments;
};

/** Reads a "modl" chunk; its shadow's shape is left out. */
Error readModel(const UcfbChunk &chunk, Model &out);

/**
 * A triangle strip as separate triangles, all wound the same way; those
 * with two corners the same, which only join strips, are left out.
 * @param data The strip's 16-bit indexes.
 * @return False if an index isn't below `vertices`.
 */
bool unpackStrip(const uint8_t *data, size_t count, size_t vertices, std::vector<uint32_t> &out);

} // namespace reluva::zero
