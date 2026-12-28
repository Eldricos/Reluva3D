// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/game/game_view.h"

#include "graphics/gfx3d.h"

#include <algorithm>

namespace reluva::stlegacy {

namespace {

constexpr Color kSpace = {0, 0, 0};
// The camera stays this far out from the player's ship at the least, in
// the game's units: about a ship's length.
constexpr float kNearest = 50;
// How far the scene is drawn about the ship: the camera's depth.
constexpr float kSceneRadius = 60000;

} // namespace

Error GameView::begin(gfx::Renderer3D &renderer, const Game &game, GraphicsDetail detail) {
    _scene.load(_files, game.map(), game.mapBytes());
    _gpu.setDetail(detail);
    if (Error e = _gpu.begin(renderer, _textures))
        return e;
    _scene.addParts(_gpu, _files, true);
    return Error::success();
}

void GameView::draw(const Game &game, const Surface *overlay) {
    gfx::Vec3 centre{};
    float radius = kNearest;
    if (const GameObject *player = game.player())
        for (const GpuMap::Object &o : _scene.objects())
            if (o.index == player->mapIndex) {
                centre = o.centre;
                radius = std::max(o.radius, kNearest);
            }
    const GpuView view = _camera.view(centre, radius, kSceneRadius);
    _scene.addInstances(_gpu, view.viewProj);
    _gpu.draw(view, kSpace, overlay);
}

} // namespace reluva::stlegacy
