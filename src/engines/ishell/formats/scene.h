// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "video/quicktime.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::ishell {

/** A place in a node's picture the player can click. */
struct SceneHotSpot {
    int id = 0; ///< Its number in the picture of hot spots, 1 to 255.
    std::string name;

    /** The node it's a link to, 0 for none, and the view to have there: the node's own for one that isn't set. */
    ///@{
    int toNode = 0;
    std::optional<float> toPan;
    std::optional<float> toTilt;
    std::optional<float> toFov;
    ///@}
};

/** One place of a scene: a view all around, or a still picture. */
struct SceneNode {
    int id = 0;
    std::vector<SceneHotSpot> hotSpots;

    bool around = true; ///< Else a still picture (an object with a single view).
    /** The limits and the first of each angle, in degrees; the field of view is from top to bottom. */
    ///@{
    float minTilt = 0;
    float maxTilt = 0;
    float minFov = 0;
    float maxFov = 0;
    float pan = 0;
    float tilt = 0;
    float fov = 0;
    ///@}
    int64_t time = 0;          ///< When it's shown, in the movie's units.
    uint32_t pictureTrack = 0; ///< The ids of the tracks its picture and its hot spots are in.
    uint32_t hotSpotTrack = 0; ///< 0 for none.
};

/**
 * A QuickTime VR 2 scene (docs/engines/ishell/games/crystalkey/formats/scenes.md):
 * nodes, each with a picture and one of its hot spots.
 */
class Scene {
public:
    /** Reads every node; their pictures are read as they're asked for. */
    Error open(const std::filesystem::path &file);

    /** The view's size. */
    ///@{
    int width() const { return _width; }
    int height() const { return _height; }
    ///@}
    /** The node to begin in. */
    int defaultNode() const { return _defaultNode; }
    /** In the file's order. */
    const std::vector<SceneNode> &nodes() const { return _nodes; }
    /** One by its number; null without one. */
    const SceneNode *node(int id) const;

    /**
     * Reads a node's picture (RGBA32), stored on its side when it's all
     * around, and the hot spots' of the same size, each pixel one's number
     * (CLUT8, empty without any).
     */
    Error readPictures(const SceneNode &node, Surface &picture, Surface &hotSpots);

private:
    Error readPicture(uint32_t track, int64_t time, Surface &out, bool indices);

    quicktime::Movie _movie;
    std::vector<SceneNode> _nodes;
    int _width = 0;
    int _height = 0;
    int _defaultNode = 0;
};

} // namespace reluva::ishell
