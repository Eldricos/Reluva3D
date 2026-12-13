// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/collision.h"

#include "audio/reverb.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::idtech3 {

/**
 * A level's EAX Manager data (`eagle/<map>.eal`), which Jedi Outcast hands
 * to Creative's EaxMan.dll: reverb environments, materials between rooms,
 * and a BSP tree that tells which room a point is in. Points are DS3D's:
 * the game's (x, z, y). See docs/engines/idtech3/formats/eal.md.
 */
struct EalFile {
    /// What lies between two rooms: obstruction when `flags` is 1, else
    /// occlusion. Levels in mB.
    struct Material {
        int32_t level = 0;
        float lfRatio = 0.25f;
        float roomRatio = 1.5f;
        uint32_t flags = 3;
    };
    struct Environment {
        std::string name;
        audio::ReverbSettings settings;
    };
    /// A splitting plane: `front` and `back` are nodes, or leaves when
    /// kLeaf is set.
    struct Node {
        Vec3f point{};
        Vec3f normal{};
        int32_t front = 0;
        int32_t back = 0;
    };
    static constexpr uint32_t kLeaf = 0x80000000u;
    /// An obstacle inside a room, around which sound is diffracted.
    struct Box {
        int32_t room = -1;
        Vec3f min{};
        Vec3f max{};
    };

    // gdfm: the most diffraction takes off (mB), the lows' share of it,
    // and the angle (degrees) round an edge at which it is all there.
    int32_t diffractionLevel = -6000;
    float diffractionLFRatio = 0.25f;
    int32_t diffractionAngle = 90;
    audio::ReverbSettings defaultEnvironment; // denv; EAX 3.0's generic if none
    Material defaultMaterial;                 // dmat
    std::vector<Environment> environments;
    std::vector<Material> materials;

    // The first geometry set, the one the game asks about (every shipped
    // file has one).
    int32_t root = -1;
    std::vector<int32_t> roomEnvironments; // by room; -1 the default
    // By (listener room + 1, source room + 1), rooms + 1 wide: -2 nothing
    // between, -1 the default material, else a material.
    std::vector<int32_t> roomMaterials;
    std::vector<Node> nodes;
    std::vector<int32_t> leafRooms; // -1 outside every room
    std::vector<Box> boxes;         // by room, ascending
};

// False if the data isn't an EAX Manager 3.0 file or is cut short.
bool parseEal(const std::vector<uint8_t> &data, EalFile &out);

} // namespace reluva::idtech3
