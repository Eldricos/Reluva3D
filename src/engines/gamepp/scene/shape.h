// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::gamepp {

/** The corners that a script gives of a shape it draws itself, instead of a file. */
struct ShapeCorners {
    std::vector<Model::Vec3> places;
    std::vector<std::array<float, 4>> colours; ///< One for each place, or one for all; none for white.
    std::vector<std::array<float, 2>> uvs;     ///< The same.
    void keep(Snapshot &s) { s(places, colours, uvs); }
};

/** How a script joins them up. */
struct ShapeLines {
    /** A square turned to the camera, about one of the places. */
    struct Sprite {
        uint32_t corner = 0;
        float width = 1;
        float height = 1;
        int32_t angle = 0; ///< In 65536ths of a turn.
        void keep(Snapshot &s) { s(corner, width, height, angle); }
    };
    /** An end of a ribbon, whose flat side is turned to the camera. */
    struct End {
        uint32_t corner = 0;
        float width = 1;     ///< To either side of it.
        float across = 0.5f; ///< The same, of the texture.
        void keep(Snapshot &s) { s(corner, width, across); }
    };
    std::vector<uint16_t> triangles; ///< In threes.
    std::vector<uint16_t> lines;     ///< In twos.
    std::vector<Sprite> sprites;
    std::vector<End> ribbons; ///< In twos.
    void keep(Snapshot &s) { s(triangles, lines, sprites, ribbons); }
};

/**
 * Where a picture's corners are from its middle, to the right and up as
 * the camera has it: top left, top right, bottom left, bottom right.
 * @param angle In 65536ths of a turn.
 */
std::array<std::array<float, 2>, 4> spriteCorners(float width, float height, int32_t angle);

} // namespace reluva::gamepp
