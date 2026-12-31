// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** A model (.rto), as docs/engines/gamepp/formats/rto.md describes. */
struct Model {
    using Vec3 = std::array<float, 3>;

    /** Triangles of one vertex list, on one joint, with one material. */
    struct Part {
        bool visible = false;
        uint32_t node = 0;
        uint32_t vertices = 0;   ///< In vertexLists.
        uint32_t primitives = 0; ///< In primitiveLists.
        uint32_t material = 0;
        uint32_t joint = 0;
    };
    /** A place on a joint where another object goes: a crew member, a shot. */
    struct Mount {
        std::string name;
        uint32_t joint = 0;
        uint32_t number = 0;
        std::array<float, 9> axes{};
        Vec3 place{};
    };
    struct Node {
        uint32_t parent = 0;
        uint32_t joint = 0;
        Vec3 centre{};
        float radius = 0;
        uint32_t beneath = 0; ///< How many nodes; from version 5 on.
        uint32_t unknown = 0; ///< From version 6 on.
    };
    struct Weight {
        uint32_t joint = 0;
        float weight = 0;
    };
    struct Vertex {
        Vec3 place{}; ///< From where the part's joint is at rest.
        Vec3 normal{};
        std::array<uint8_t, 4> colour{255, 255, 255, 255};
        std::array<uint8_t, 4> colour2{};
        std::array<float, 2> uv{};
        std::vector<Weight> weights;
    };
    struct VertexList {
        bool hasNormals = false;
        bool hasColours = false;
        bool hasWeights = false;
        uint32_t uvSets = 0; ///< Only the first is kept.
        std::vector<Vertex> vertices;
    };
    /** Indices into the part's vertex list. */
    struct PrimitiveList {
        std::vector<uint16_t> points;
        std::vector<uint16_t> lines;     ///< In twos.
        std::vector<uint16_t> triangles; ///< In threes.
        std::vector<uint16_t> quads;     ///< In fours.
    };
    struct Layer {
        std::string texture; ///< A file in Subsystems/RE3D/Textures; empty for none.
        std::array<uint32_t, 3> unknown{};
        std::array<bool, 2> flags{};
    };
    /** What of a texture is seen through. */
    enum See : uint32_t {
        kSolid = 0,
        kKeyed = 1,   ///< Where it's magenta, 255 0 255.
        kBlended = 2, ///< By its alpha.
    };
    struct Material {
        std::string name;
        bool present = false; ///< Whether it has any of what follows.
        /** The second is a See value; the others are 0 in every file. */
        std::array<uint32_t, 3> modes{};
        std::array<bool, 4> flags{};
        std::array<std::array<uint8_t, 4>, 4> colours{};
        std::array<float, 6> numbers{};
        std::array<Layer, 2> layers;
    };
    struct Joint {
        std::string name;
        uint32_t parent = 0; ///< An earlier one, or itself for one that hangs on none.
        Vec3 place{};        ///< In the model, at rest.
    };
    /**
     * A piece of ground drawn at a level of detail by how far it is from
     * the camera: at 0 for nearer than the second distance, and so on.
     */
    struct Detail {
        uint32_t joint = 0;
        Vec3 centre{};
        std::vector<float> distances; ///< Squared; one for each level, the first 0.
    };
    /** Parts drawn only while a piece of ground and the one beside it are at these levels. */
    struct DetailParts {
        uint32_t first = 0;
        uint32_t end = 0;
        uint32_t piece = 0; ///< In `details`.
        uint32_t level = 0;
        uint32_t beside = 0; ///< In `details`; `piece` itself at the ground's edge.
        uint32_t besideLevel = 0;
    };

    uint32_t id = 0;
    uint32_t version = 0;
    Vec3 centre{};
    float radius = 0;
    /** The third is set in the models with weights, whose later roots follow the first. */
    std::array<bool, 4> flags{};
    std::vector<Part> parts;
    std::vector<Mount> mounts;
    std::vector<Node> nodes;
    std::vector<VertexList> vertexLists;
    std::vector<PrimitiveList> primitiveLists;
    std::vector<Material> materials;
    std::vector<Joint> joints;
    std::vector<Detail> details;
    std::vector<DetailParts> detailParts;

    /** Whether parts are drawn with the pieces of ground at these levels, one for each of `details`. */
    static bool drawnAt(const DetailParts &parts, std::span<const uint32_t> levels);
};

/** An animation (.rta), as docs/engines/gamepp/formats/rta.md describes. */
struct Animation {
    /** What a joint does in a frame, on top of how the model is at rest. */
    struct Turn {
        float scale = 1;
        std::array<float, 4> rotation{0, 0, 0, 1}; ///< A quaternion, x y z w.
        std::array<float, 3> offset{};
    };
    uint32_t id = 0;
    uint32_t version = 0;
    std::vector<std::vector<Turn>> frames; ///< Each has every joint.
};

/** Reads a model or an animation; fails, saying how, on one that doesn't fit together. */
///@{
Error readModel(std::span<const uint8_t> data, Model &out);
Error readAnimation(std::span<const uint8_t> data, Animation &out);
///@}

/** The id in a .3dm or .3da, which starts the name of the .rto or .rta it stands for. */
Error readModelId(std::span<const uint8_t> data, int32_t &out);

/** Where a joint is in a pose: a place in the model is `axes`' rows times one in the joint, plus `place`. */
struct JointPose {
    std::array<float, 9> axes{1, 0, 0, 0, 1, 0, 0, 0, 1};
    Model::Vec3 place{};
};

/**
 * Where every joint is.
 * @param turns A frame of an animation of these joints; empty for the
 *        model at rest. A joint it doesn't have stays as it is at rest.
 * @param first What's done to a joint before the animation turns it, in
 *        its own space.
 */
std::vector<JointPose> poseOf(const Model &model, std::span<const Animation::Turn> turns,
                              const std::map<uint32_t, JointPose> &first = {});

/** A part's vertices placed in the model by a pose, with their normals turned. */
struct PlacedVertex {
    Model::Vec3 place{};
    Model::Vec3 normal{};
};
std::vector<PlacedVertex> placeVertices(const Model &model, const Model::Part &part, std::span<const JointPose> pose);

} // namespace reluva::gamepp
