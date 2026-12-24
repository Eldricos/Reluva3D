// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/stacademy/formats/models.h"
#include "engines/stacademy/game/game_files.h"
#include "image/image.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::stacademy {

/** A triangle of a whole ship or object, ready to draw. */
struct ObjectTriangle {
    struct Corner {
        std::array<float, 3> position; ///< X right, Y up, Z away.
        std::array<float, 2> texture;
    };
    std::array<Corner, 3> corners;
    std::array<float, 3> normal; ///< Out of its front.
    Color color;                 ///< Where it has no picture.
    float diffuse = 1.0f;
    float luminosity = 0.0f;
    int picture = -1; ///< In ObjectModel::pictures.
    bool twoSided = false;
};

/** A ship, planet or other object as a scene puts it together. */
struct ObjectModel {
    std::vector<ObjectTriangle> triangles;
    std::vector<image::Image> pictures;
    std::vector<std::string> missing; ///< Models and pictures the scene names that aren't in the game.
    float radius = 0.0f;              ///< From its origin to its furthest corner.
};

/**
 * Loads a scene (`.LWS`) as it stands at `frame`, or a model alone (`.LWO`,
 * `.LWB`), with its pictures.
 */
Error loadObjectModel(const GameFiles &files, const std::string &name, int frame, ObjectModel &out);

} // namespace reluva::stacademy
