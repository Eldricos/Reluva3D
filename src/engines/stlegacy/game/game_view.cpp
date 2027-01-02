// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/game_view.h"

#include "graphics/gfx3d.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::stlegacy {

namespace {

constexpr Color kSpace = {0, 0, 0};
// The camera stays this far out from the player's ship at the least, in
// the game's units: about a ship's length.
constexpr float kNearest = 50;
// How far the scene is drawn about the ship: the camera's depth.
constexpr float kSceneRadius = 60000;

// The cinematic camera's view, from its place along its forward, in the
// viewer's axes (z up); what it looks at a thousand units on, for the
// shadows' scale.
GpuView shotView(const CameraFrame &camera) {
    GpuView v;
    const std::array<float, 3> target = {camera.at[0] + camera.forward[0] * 1000,
                                         camera.at[1] + camera.forward[1] * 1000,
                                         camera.at[2] + camera.forward[2] * 1000};
    v.eye = viewerAxes(camera.at.data());
    v.centre = viewerAxes(target.data());
    gfx::Vec3 forward{v.centre[0] - v.eye[0], v.centre[1] - v.eye[1], v.centre[2] - v.eye[2]};
    const float dist = std::sqrt(forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2]);
    for (float &c : forward)
        c /= dist;
    v.radius = kNearest;
    v.fovY = 0.8f;
    const float zFar = dist + 2 * kSceneRadius;
    const gfx::Mat4 proj = gfx::perspective(v.fovY, float(v.width) / float(v.height), zFar / 20000, zFar);
    v.viewProj = gfx::multiply(proj, gfx::lookAlong(v.eye, forward, {0, 0, 1}));
    v.screenSize = shadowScreenSize(v.radius, std::max(dist, 1.0f), v.fovY, v.height);
    return v;
}

} // namespace

Error GameView::begin(gfx::Renderer3D &renderer, const Game &game, GraphicsDetail detail) {
    _scene.load(_files, game.map(), game.mapBytes());
    _gpu.setDetail(detail);
    if (Error e = _gpu.begin(renderer, _textures))
        return e;
    _scene.addParts(_gpu, _files, true);
    _drawn.assign(game.world().objects().size(), -1);
    for (size_t i = 0; i < game.world().objects().size(); ++i)
        for (size_t k = 0; k < _scene.objects().size(); ++k)
            if (_scene.objects()[k].index == game.world().objects()[i].mapIndex)
                _drawn[i] = int(k);
    return Error::success();
}

void GameView::draw(const Game &game, const Surface *overlay) {
    const std::vector<GameObject> &objects = game.world().objects();
    for (size_t i = 0; i < objects.size() && i < _drawn.size(); ++i)
        if (_drawn[i] >= 0)
            _scene.place(size_t(_drawn[i]), objects[i].transform.data(), objects[i].modelScale);
    GpuView view;
    if (game.director() || game.chaseCamera().started()) {
        view = shotView(game.camera());
    } else {
        gfx::Vec3 centre{};
        float radius = kNearest;
        if (const GameObject *player = game.player())
            for (size_t i = 0; i < objects.size() && i < _drawn.size(); ++i)
                if (&objects[i] == player && _drawn[i] >= 0) {
                    centre = _scene.objects()[size_t(_drawn[i])].centre;
                    radius = std::max(_scene.objects()[size_t(_drawn[i])].radius, kNearest);
                }
        view = _camera.view(centre, radius, kSceneRadius);
    }
    _scene.addInstances(_gpu, view.viewProj);
    _gpu.draw(view, kSpace, overlay);
}

} // namespace reluva::stlegacy
