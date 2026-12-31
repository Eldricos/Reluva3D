// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Models and landscapes drawn in software, for the data viewer and
// reluva-tool: the same picture everywhere, with or without a 3D card.

#include "common/types.h"
#include "engines/gamepp/formats/maps.h"
#include "engines/gamepp/formats/model.h"
#include "engines/gamepp/game_files.h"
#include "graphics/soft3d/rasterizer.h"
#include "graphics/soft3d/view3d.h"
#include "image/image.h"

#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** The models' textures, by the names materials give, read as they're wanted. */
class TextureStore {
public:
    /** @param files Outlives this. */
    explicit TextureStore(const GameFiles &files);
    /** The texture, or nullptr if it isn't there or can't be read. */
    const image::Image *find(const std::string &name);
    /** Those asked for and not found. */
    std::vector<std::string> missing() const;

private:
    const GameFiles &_files;
    std::map<std::string, std::unique_ptr<image::Image>> _read; // by lower-case name; empty for a missing one
};

/** A sphere that holds what's drawn, in the viewer's space. */
struct Extent {
    soft3d::Vec centre{0, 0, 0};
    float radius = 0;
};

/** The game's x right, y up, z ahead as soft3d's x right, y ahead, z up. */
inline soft3d::Vec toView(const Model::Vec3 &v) {
    return {v[0], v[2], v[1]};
}

/** The parts of a model that are drawn: the visible ones, at the first level of detail. */
std::vector<size_t> drawnParts(const Model &model);

Extent extentOf(const Model &model, std::span<const JointPose> pose);

/** Draws a model in a pose, lit from over the camera. Returns how many triangles it has. */
size_t drawModel(Surface &screen, const soft3d::OrbitCamera &camera, const Model &model,
                 std::span<const JointPose> pose, TextureStore &textures);

/**
 * Draws the ground, lit, in the colours given: one for each of the map's
 * points, by rows along x.
 */
void drawGround(Surface &screen, const soft3d::OrbitCamera &camera, const HeightMap &map,
                std::span<const Color> colours);

} // namespace reluva::gamepp
