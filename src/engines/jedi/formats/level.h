// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/jedi/formats/text.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * A level's shape: rooms seen from above, with their heights, which grow
 * downwards (.lev; docs/engines/jedi/games/darkforces/formats/lev.md).
 */
struct Level {
    /** The flags of sectors and walls that Reluva uses so far, all in the first of the three numbers. */
    ///@{
    static constexpr int kSectorSky = 0x1;
    static constexpr int kSectorPit = 0x80;
    static constexpr int kSectorDoor = 0x2;
    static constexpr int kSectorBlastDoor = 0x40;
    /** Seen from a sector with a sky or a pit, it goes on over the wall between. */
    ///@{
    static constexpr int kSectorJoinsSky = 0x8;
    static constexpr int kSectorJoinsPit = 0x100;
    ///@}
    static constexpr int kSectorLevelSky = 0x400;      // its sky and pit meet at the horizon, over its walls
    static constexpr int kSectorHidesNothing = 0x8000; // nothing in the sector it's seen from
    static constexpr int kSectorSecret = 0x80000;
    ///@}

    /** A texture on a wall, a floor or a ceiling. */
    struct Surface {
        int texture = -1; // in Level::textures; -1 for none
        Fixed x = 0;      // how far it is moved
        Fixed y = 0;
    };

    /** A corner, seen from above. */
    struct Vertex {
        Fixed x = 0;
        Fixed z = 0;
    };

    struct Wall {
        /** Its ends, in the sector's vertices, with the sector on the right going from left to right. */
        ///@{
        int left = 0;
        int right = 0;
        ///@}
        Surface middle;
        Surface top;
        Surface bottom;
        Surface sign; // a switch or a sign, over the others
        /** The sector it opens on, and that sector's wall facing it; -1 for a solid wall. */
        ///@{
        int adjoin = -1;
        int mirror = -1;
        ///@}
        std::array<int, 3> flags{};
        int light = 0; // added to the sector's
    };

    struct Sector {
        int number = 0;
        std::string name; // for the level's .inf; often empty
        int light = 0;    // 0 to 31
        Surface floor;
        Surface ceiling;
        Fixed floorHeight = 0;
        Fixed ceilingHeight = 0;
        Fixed secondHeight = 0; // a depth of water below the floor, or a walkway above it
        std::array<int, 3> flags{};
        int layer = 0; // the map's
        std::vector<Vertex> vertices;
        std::vector<Wall> walls;
    };

    std::string name;
    std::string palette;
    std::string music;
    /** How many pixels of the sky go by in a whole turn, across and up. */
    ///@{
    Fixed parallaxX = 0;
    Fixed parallaxY = 0;
    ///@}
    std::vector<std::string> textures; // file names; empty for "<NoTexture>"
    std::vector<Sector> sectors;
};

/** Fails where the game would, and for a wall, vertex, sector or texture that isn't there. */
Error parseLevel(const std::vector<uint8_t> &data, Level &out);

} // namespace reluva::jedi
