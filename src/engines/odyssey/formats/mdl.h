// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::odyssey {

/** A node's flags: its kind (mdl.md, Node kinds). */
///@{
constexpr uint16_t kMDLHeader = 0x001;
constexpr uint16_t kMDLLight = 0x002;
constexpr uint16_t kMDLEmitter = 0x004;
constexpr uint16_t kMDLReference = 0x010;
constexpr uint16_t kMDLMesh = 0x020;
constexpr uint16_t kMDLSkin = 0x040;
constexpr uint16_t kMDLDangly = 0x100;
constexpr uint16_t kMDLAABB = 0x200;
constexpr uint16_t kMDLSaber = 0x800;
///@}

/** Controller types the files show on every model's nodes (mdl.md, Controllers). */
///@{
constexpr uint32_t kMDLPosition = 8;
constexpr uint32_t kMDLOrientation = 20;
constexpr uint32_t kMDLScale = 36;
constexpr uint32_t kMDLSelfIllumination = 100;
constexpr uint32_t kMDLAlpha = 132; // Torlack's alpha is 128; what 132 does is open
// A light's.
constexpr uint32_t kMDLLightColor = 76;
constexpr uint32_t kMDLLightRadius = 88;
constexpr uint32_t kMDLLightMultiplier = 140;
// An emitter's, as the program's text-model reader names them (mdl.md).
constexpr uint32_t kMDLAlphaEnd = 80;
constexpr uint32_t kMDLAlphaStart = 84;
constexpr uint32_t kMDLBirthrate = 88;
constexpr uint32_t kMDLDrag = 100;
constexpr uint32_t kMDLFps = 104;
constexpr uint32_t kMDLFrameEnd = 108;
constexpr uint32_t kMDLFrameStart = 112;
constexpr uint32_t kMDLGravity = 116;
constexpr uint32_t kMDLLifeExpectancy = 120;
constexpr uint32_t kMDLRandomVelocity = 140;
constexpr uint32_t kMDLSizeStart = 144;
constexpr uint32_t kMDLSizeEnd = 148;
constexpr uint32_t kMDLSizeStartY = 152;
constexpr uint32_t kMDLSizeEndY = 156;
constexpr uint32_t kMDLSpread = 160;
constexpr uint32_t kMDLVelocity = 168;
constexpr uint32_t kMDLXSize = 172;
constexpr uint32_t kMDLYSize = 176;
constexpr uint32_t kMDLAlphaMid = 216;
constexpr uint32_t kMDLPercentMid = 224;
constexpr uint32_t kMDLSizeMid = 232;
constexpr uint32_t kMDLSizeMidY = 236;
constexpr uint32_t kMDLColorMid = 284;
constexpr uint32_t kMDLColorEnd = 380;
constexpr uint32_t kMDLColorStart = 392;
///@}

/**
 * A node's track of keys: a time and values for each row. Read as the
 * files hold them; what each type does is the engine's. An orientation's
 * row is x, y, z, w, a packed one's unpacked so.
 */
struct MDLController {
    uint32_t type = 0;
    uint8_t columns = 0; // as stored: 0x10 added for bezier keys
    bool bezier = false; // three values a column, as Torlack has it
    bool packed = false; // an orientation of one value a key: see unpackOrientation()
    size_t width = 0;    // values a row
    std::vector<float> times;
    std::vector<float> values; // width a row
    std::vector<uint32_t> raw; // a packed orientation's values as stored

    size_t rows() const { return times.size(); }
};

/**
 * A packed orientation's rotation, x, y, z, w: x in its low 11 bits, y in
 * the next 11, z in the top 10, each field less its middle (1023, 511)
 * over it, so -1 to a little over 1; w the non-negative rest of a unit
 * length, 0 where the three come to more (mdl.md, inferred).
 */
std::array<float, 4> unpackOrientation(uint32_t bits);

/** A skin slot that no node fills. */
constexpr uint16_t kNoNode = 0xffff;

/** A face: its plane, material, neighbours across its edges and vertices. */
struct MDLFace {
    std::array<float, 3> normal{};
    float distance = 0;
    uint32_t material = 0;
    std::array<int16_t, 3> adjacent{}; // -1 for none
    std::array<uint16_t, 3> vertices{};
};

/** A box of an AABB mesh's tree: a leaf names a face, an inner box two children. */
struct MDLBox {
    std::array<float, 3> least{};
    std::array<float, 3> greatest{};
    int32_t face = -1;  // -1 in an inner box
    uint32_t plane = 0; // inner boxes' 1 to 32
    int32_t left = -1;  // index in MDLMesh::boxes, -1 in a leaf
    int32_t right = -1;
};

/** A mesh node's geometry, from the MDL and its rows in the MDX. */
struct MDLMesh {
    std::array<float, 3> least{};
    std::array<float, 3> greatest{};
    float radius = 0;
    std::array<float, 3> centre{};
    std::array<float, 3> diffuse{};
    std::array<float, 3> ambient{};
    std::string texture;   // "" for none, `NULL` read as none
    std::string lightmap;  // the second texture
    bool shadow = false;   // casts one ("mdl info")
    bool render = false;   // drawn ("mdl info")
    uint32_t rowFlags = 0; // what an MDX row holds
    std::vector<MDLFace> faces;
    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 3>> normals;
    std::vector<std::array<float, 2>> uv;  // the texture's
    std::vector<std::array<float, 2>> uv2; // the lightmap's
    // A skin's: four bones a vertex, by slot, with their weights. Each
    // slot's node, an index in Model::nodes() (kNoNode for none), and
    // what takes the skin's vertices from the mesh's place into that
    // node's at rest: a rotation (w, x, y, z), then a move.
    std::vector<std::array<float, 4>> weights;
    std::vector<std::array<int8_t, 4>> bones; // -1 where the weight is 0
    std::vector<uint16_t> slotNodes;
    std::vector<std::array<float, 4>> slotTurns;
    std::vector<std::array<float, 3>> slotMoves;
    // A dangly mesh's: how far each vertex may move, and how.
    std::vector<float> constraints;
    float displacement = 0;
    float tightness = 0;
    float period = 0;
    // An AABB mesh's tree, its root first.
    std::vector<MDLBox> boxes;
};

/** A light's settings, laid out as Torlack has Neverwinter Nights'. */
struct MDLLight {
    float flareRadius = 0;
    std::vector<float> flareSizes;
    std::vector<float> flarePositions;
    std::vector<std::array<float, 3>> flareColorShifts;
    std::vector<std::string> flareTextures;
    uint32_t priority = 0;
    bool ambientOnly = false;
    uint32_t dynamicType = 0;
    bool affectDynamic = false;
    bool shadow = false;
    bool fading = false;
};

/** An emitter's mapped fields; its many controllers are on its node. */
struct MDLEmitter {
    uint32_t xGrid = 0;
    uint32_t yGrid = 0;
    uint32_t spaceType = 0;
    std::string update; // `single`, `fountain`, `explosion`, `lightning`, as written
    std::string render;
    std::string blend;
    std::string texture;
    std::string chunk; // a model's name, or ""
};

/** A node of a model or an animation. */
struct MDLNode {
    uint16_t flags = 0;
    uint16_t supernode = 0;
    uint16_t number = 0;
    std::string name; // by number, from the names array
    int parent = -1;  // index in the tree's nodes
    std::vector<int> children;
    std::array<float, 3> position{};
    std::array<float, 4> orientation{1, 0, 0, 0}; // w, x, y, z
    std::vector<MDLController> controllers;
    std::unique_ptr<MDLMesh> mesh;
    std::unique_ptr<MDLLight> light;
    std::unique_ptr<MDLEmitter> emitter;
    std::string reference; // a referenced model's name
    bool reattachable = false;
};

/** An animation: its tree of controller-only nodes, and its events. */
struct MDLAnimation {
    struct Event {
        float time = 0;
        std::string name;
    };
    std::string name;
    float length = 0;     // seconds
    float transition = 0; // seconds ("mdl info")
    std::string root;     // one of the model's nodes' names
    std::vector<Event> events;
    std::vector<MDLNode> nodes; // the root first, parents before children
};

/**
 * A binary model, an MDL and its MDX, as
 * docs/engines/odyssey/games/kotor/formats/mdl.md describes. Every offset
 * is checked inside its file; a model's supermodel is only named.
 */
class Model {
public:
    /**
     * Reads a model from its two files' bytes; `mdx` may be empty if the
     * MDL says its MDX is.
     * @return An error naming what doesn't read; the model is then empty.
     */
    Error load(const std::vector<uint8_t> &mdl, const std::vector<uint8_t> &mdx);

    const std::string &name() const { return _name; }
    uint8_t classification() const { return _classification; }
    /** The model header's byte 3: Torlack's fog flag. */
    bool fog() const { return _fog; }
    float animationScale() const { return _animationScale; }
    /** The supermodel's name, "" for none (`NULL`). */
    const std::string &supermodel() const { return _supermodel; }
    /** The names array, by node number. */
    const std::vector<std::string> &names() const { return _names; }
    /** The tree: the root first, parents before children. */
    const std::vector<MDLNode> &nodes() const { return _nodes; }
    const std::vector<MDLAnimation> &animations() const { return _animations; }
    /** The node of a name, ignoring case, or -1. */
    int find(const std::string &name) const;

private:
    std::string _name;
    uint8_t _classification = 0;
    bool _fog = false;
    float _animationScale = 1;
    std::string _supermodel;
    std::vector<std::string> _names;
    std::vector<MDLNode> _nodes;
    std::vector<MDLAnimation> _animations;
};

} // namespace reluva::odyssey
