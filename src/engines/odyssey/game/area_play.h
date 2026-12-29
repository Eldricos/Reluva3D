// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game in an area: the module loaded, its area drawn from the camera
// that follows the player (docs/engines/odyssey/games/kotor/systems/camera.md).

#include "engines/odyssey/render/area.h"
#include "engines/odyssey/render/area_view.h"
#include "engines/odyssey/render/scene.h"

#include "common/events.h"
#include "common/types.h"
#include "graphics/gfx3d.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::odyssey {

class TalkTable;

namespace kotor {
class Resources;
}

/** Where the camera is and the way it looks. */
struct CameraPlace {
    gfx::Vec3 eye{};
    gfx::Vec3 forward{1, 0, 0};
};

/**
 * The camera of a style, turned `yaw` radians anticlockwise from east
 * about the player standing at `feet`: `distance` back from a point
 * `height` above what it follows, tilted `pitch` from straight down.
 */
CameraPlace followCamera(const Area::CameraStyle &style, const gfx::Vec3 &feet, float yaw);

/** A module played: its area, and the player's camera. */
class AreaPlay {
public:
    /**
     * Loads `module` and its first area, the camera behind where it puts
     * the player.
     *
     * @param keys The controls' keys, in controlTable()'s order.
     */
    Error open(kotor::Resources &resources, const TalkTable *talk, gfx::Renderer3D &renderer, const std::string &module,
               int width, int height, std::vector<int> keys);
    void close();

    void event(const Event &ev);
    /** Lets `seconds` pass. */
    void update(float seconds);
    /** Begins a frame and draws the area into it; the caller ends the frame. */
    void draw();

    const Area *area() const { return _area.get(); }
    const CameraPlace &camera() const { return _camera; }
    /** The camera's turn, in radians anticlockwise from east. */
    float yaw() const { return _yaw; }

private:
    bool held(const char *action) const;

    std::unique_ptr<TextureCache> _textures;
    std::unique_ptr<Area> _area;
    std::unique_ptr<AreaView> _view;
    gfx::Renderer3D *_renderer = nullptr;
    int _width = 0;
    int _height = 0;
    std::vector<int> _keys;
    std::vector<int> _down; // the controls' key codes held
    gfx::Vec3 _feet{};
    float _yaw = 0;
    float _time = 0;
    CameraPlace _camera;
};

} // namespace reluva::odyssey
