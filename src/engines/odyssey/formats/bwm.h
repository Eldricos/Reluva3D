// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::odyssey {

/**
 * A walkmesh (`BWM V1.0`): a room's (WOK), a placeable's (PWK) or a
 * door's (DWK), as docs/engines/odyssey/games/kotor/formats/bwm.md
 * describes. A room's is in the area's coordinates (inferred).
 */
struct Walkmesh {
    /** A box of the tree over the faces: a leaf names a face. */
    struct Box {
        std::array<float, 3> least{};
        std::array<float, 3> greatest{};
        int32_t face = -1;  // -1 in an inner box
        uint32_t plane = 0; // inner boxes' 1 to 32, as the model's tree has them
        int32_t left = -1;  // index of the child box, -1 in a leaf
        int32_t right = -1;
    };
    /** A walkable face's open edge, and the layout's room it leads to. */
    struct Edge {
        int32_t edge = 0;  // face x 3 + edge
        int32_t room = -1; // a room's index in the layout (inferred), -1 for none
    };

    bool room = false; // the header's 1: a WOK
    std::array<std::array<float, 3>, 5> points{};
    std::vector<std::array<float, 3>> vertices;
    std::vector<std::array<uint32_t, 3>> faces;
    std::vector<uint32_t> materials; // rows of surfacemat.2da
    std::vector<std::array<float, 3>> normals;
    std::vector<float> distances;
    std::vector<Box> boxes;                        // the root first
    std::vector<std::array<int32_t, 3>> adjacency; // a walkable face's neighbours: face x 3 + edge, or -1
    std::vector<Edge> edges;
    std::vector<uint32_t> perimeters; // one past each closed loop's last edge

    /**
     * Reads a walkmesh. Every part is checked inside the file, and every
     * index in range.
     * @return An error naming what doesn't read; the walkmesh is then empty.
     */
    Error load(const std::vector<uint8_t> &bytes);
};

} // namespace reluva::odyssey
