// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Mad3D models (`.m3d`, versions 1.4 to 2.06) and the chunk database's
// files, as Legacy.exe's Mad3D_Stream reads them: a node tree whose meshes
// hold positions, normals, texture coordinates and face groups, with
// lighting materials, animation channels and the chunk files' pieces of
// ships breaking apart. Parts whose use isn't traced are kept as their
// bytes' count. See docs/engines/stlegacy/formats/m3d.md.

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::stlegacy {

/** The three magics 0x58e5a0 takes. */
enum class M3dMagic { kStarTrekDb, kStorm3d, kMad3d };

/** A texture a face group or chunk material names, in its slot. */
struct M3dTexture {
    /** Without an extension; GameFiles::findTexture() finds it. */
    std::string name;
    /** OR'd with the program's own texture flags (0x56aa40). */
    uint32_t flags = 0;
};

/** The texture slots from 1.99, in the file's order (as the writer at 0x56aad0 orders them). */
enum M3dSlot { kM3dDiffuse, kM3dNormal, kM3dSpecular, kM3dDetail, kM3dGlow };

/** A lighting material (0x58e820). */
struct M3dMaterial {
    std::string name;
    float ambient[3] = {};
    float diffuse[3] = {};
    float specular[3] = {};
    float power = 0;
    /** Neither traced: a byte to 1.98 (less 1 to 1.4), else 4 bytes; flags a byte from 1.9, 4 bytes from 1.99. */
    uint32_t model = 0;
    uint32_t flags = 0;
};

/** A texture material of the files before 1.7 (0x58f230). */
struct M3dOldTexture {
    std::string name;
    std::string file;
    /** Not traced. */
    uint32_t value = 0;
    uint8_t bytes[3] = {};
};

/** A corner of a face: indices into its mesh's positions, normals and texture coordinates. */
struct M3dVertex {
    uint32_t position = 0;
    uint32_t normal = 0;
    uint32_t texcoord = 0;
};

/** A face group: the triangles of a mesh drawn with one material (0x56c9f0). */
struct M3dFaceGroup {
    uint32_t faces = 0;
    /** A lighting material's name; empty in chunk geometry. */
    std::string material;
    /** From 1.94: n before 1.99, then 4, then 5 from 2.0 in M3dSlot's order. */
    std::vector<M3dTexture> textures;
    /** From 1.94: "default", "alpha" and the like. */
    std::string effect;
    /** From 2.05: always empty in the install; not traced. */
    std::string extra;
    /**
     * The group's vertices. Before 1.97 each face's three corners are its
     * own vertices; before 2.02 a corner's normal is its position's.
     */
    std::vector<M3dVertex> vertices;
    /** faces x 3, into `vertices`. */
    std::vector<uint32_t> indices;
    /** Two vectors a vertex, 6 floats, when its mesh's flags have kTangents (from 1.97). */
    std::vector<float> tangents;
    /** An axis-aligned BSP tree, after 1.991 (0x553520): its box read, its nodes not. */
    bool hasTree = false;
    float treeMin[3] = {};
    float treeMax[3] = {};
    uint32_t treeNodes = 0;
    uint32_t treeFaces = 0;
    int16_t treeRoot = 0;
    /**
     * In a chunk geometry file, its material: -1 for the program's default
     * (0x556556), else an index into the materials the loader is given
     * (0x55657a), which can be past its own material file's: whose they are
     * isn't traced.
     */
    int32_t chunkMaterial = -1;
};

/** A mesh (0x587420). */
struct M3dMesh {
    uint32_t flags = 0;
    /** Its flags' bits whose use is traced. */
    enum Flags : uint32_t {
        kTangents = 0x02,        ///< a tangent frame a vertex
        kSelfIlluminated = 0x04, ///< before 1.94, drawn with the material named `self_illuminating` (0x5879b3)
        kNormals = 0x10,         ///< normals are stored
    };
    /** Before 1.94, the textures it names itself. */
    std::vector<M3dTexture> oldTextures;
    std::vector<float> positions; ///< 3 a position
    /** 3 a normal, as stored: the loader negates them before 2.03. */
    std::vector<float> normals;
    std::vector<float> texcoords; ///< 2 a coordinate
    std::vector<M3dFaceGroup> groups;
    /** 1 in all but 76 of the install's meshes; not traced. */
    uint8_t cull = 0;
};

/** A node's type (0x58f7dc). */
enum M3dNodeType : uint16_t {
    kM3dNode = 0,
    kM3dMeshNode = 1,
    kM3dLight = 2,
    kM3dSprite = 3,
    kM3dEmitter = 12,
};

/** A node of the tree (0x58f3d0). */
struct M3dNode {
    std::string name;
    /** From 1.96; before, nodes are known by name. */
    uint32_t id = 0;
    uint16_t type = 0;
    uint32_t parentId = 0;
    std::string parentName;
    /** The node its parent is, by id or name; -1 for none. */
    int parent = -1;
    /** Three axis rows, then the position (0x58f0f0 makes axes that aren't orthonormal so). */
    float transform[12] = {};
    /** Into M3dModel::meshes, for a mesh node; else -1. */
    int mesh = -1;
    /** A light's sub-type, colour and two numbers not traced. */
    uint8_t lightType = 0;
    float lightColor[3] = {};
    float lightValues[2] = {};
    /** A sprite node's parameters (after 1.99), or an emitter's name in the sprite tables. */
    std::string text;
};

/** An animation channel (0x58fa30). */
struct M3dChannel {
    std::string name;
    uint32_t id = 0;
    uint16_t keys = 0;
    float length = 0;
    /** As stored; the loader reads 1 to 3 and above 5 as 0 (0x58fae5). */
    uint8_t storedKind = 0;
    /** 0 a 3 x 4 matrix, 4 a vector, 5 a number. */
    uint8_t kind = 0;
    bool hasTimes = false;
    std::vector<float> values;
    std::vector<float> times;
};

/** An animation reference (0x58ea60): what a node's channel drives. */
struct M3dAnimationRef {
    /** 4, a texture's coordinates moved by a sprite table's animation, the only kind the loader takes (0x6d9588). */
    uint8_t type = 0;
    std::string node;
    std::string channel;
    /** From 1.8; not traced. */
    uint32_t value = 0;
};

/** A model. */
struct M3dModel {
    M3dMagic magic = M3dMagic::kMad3d;
    float version = 0;
    std::vector<M3dOldTexture> oldTextures;
    std::vector<M3dMaterial> materials;
    std::vector<M3dNode> nodes;
    std::vector<M3dMesh> meshes;
    std::vector<M3dChannel> channels;
    /** From 1.96. */
    uint32_t nextNodeId = 0;
    std::vector<M3dAnimationRef> animationRefs;
    /** Bytes read but not understood: the BSP trees' nodes and face lists, and the like. */
    size_t opaqueBytes = 0;
    /** Vertex and face indices past what they index. */
    size_t badIndices = 0;
    /** When reading failed: whether it was for the file's end, which the program's reads would run past too. */
    bool cutShort = false;
};

/** A chunk material file's material (0x56bcb0). */
struct M3dChunkMaterial {
    std::string name;
    std::vector<M3dTexture> textures;
    std::string effect;
    std::string extra;
};

/** A chunk of a geometry file: a mesh whose groups name their materials by index. */
struct M3dChunk {
    /** Not 0 in 287 of the install's 10,067: the loader then reads more of it from elsewhere (0x558e68); not traced. */
    uint32_t inherit = 0;
    M3dMesh mesh;
};

/** A file of the chunk database (M3D/chunks/, Mad3D_ChunkDatabase.cpp). */
struct M3dChunkFile {
    M3dMagic magic = M3dMagic::kMad3d;
    float version = 0;
    bool geometry = false;
    /** A material file's (0x557580). */
    std::vector<M3dChunkMaterial> materials;
    /** After them, not traced: 1, 2 or 3 in the install. */
    uint32_t tail = 0;
    /**
     * A geometry file's (0x558ea0): two vectors each with 4 bytes the
     * loader keeps as they are (0x5590fe), which read as numbers like a
     * radius, then the chunks. What they're for isn't traced.
     */
    float vectorA[3] = {};
    float valueA = 0;
    float vectorB[3] = {};
    float valueB = 0;
    std::vector<M3dChunk> chunks;
    size_t opaqueBytes = 0;
    size_t badIndices = 0;
    bool cutShort = false;
};

/** The oldest and newest versions the loader takes (0x58e5a0). */
constexpr float kM3dOldest = 1.4f;
constexpr float kM3dNewest = 2.06f;

/**
 * Reads a model. Little-endian; strings are a u16 length and Latin-1
 * bytes. Every byte must be read: what follows the last part is an error.
 * @return An error for a magic that isn't one, a version outside 1.4 to
 *         2.06 (which the program refuses too), a file cut short or a
 *         count past its end, or bytes left over; the reason says where.
 */
Error readM3d(const std::vector<uint8_t> &file, M3dModel &out);

/**
 * Reads a chunk database file: a material file when `geometry` is false
 * (`<name>.m3d`), else a geometry file (`<name><n>.m3d`), as the program
 * names them (0x55759d, 0x558f44). Errors as readM3d's.
 */
Error readM3dChunkFile(const std::vector<uint8_t> &file, bool geometry, M3dChunkFile &out);

/** A model's node by name, in any case; -1 when there's none. */
int m3dFindNode(const M3dModel &model, const std::string &name);

/** A node's children, in the file's order. */
std::vector<int> m3dChildren(const M3dModel &model, int node);

/** The number of triangles in a mesh. */
size_t m3dTriangles(const M3dMesh &mesh);

} // namespace reluva::stlegacy
