// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/renderer.h"

#include "engines/jedi/world/scene_drawer.h"

namespace reluva::jedi {

namespace {

// The camera is as high over the player's feet as the player is tall: 5.8 (0x30b9e).
constexpr Fixed kEyeHeight = 0x5cccc;

} // namespace

Camera cameraAtStart(const Scene &scene) {
    Vector3 place = scene.start.place;
    place.y = subtract(place.y, kEyeHeight);
    return {place, scene.start.yaw, 0, scene.start.sector};
}

SceneRenderer::SceneRenderer(const Scene &scene)
    : _exact(std::make_unique<SceneDrawer<Fixed>>(scene, _settings)),
      _fine(std::make_unique<SceneDrawer<Fine>>(scene, _settings)) {
}

SceneRenderer::~SceneRenderer() = default;

void SceneRenderer::draw(const Camera &camera, Surface &screen) {
    isFine() ? _fine->draw(camera, screen) : _exact->draw(camera, screen);
}

void SceneRenderer::drawInFront(const Picture &picture, Fixed x, Fixed y, Fixed distance) {
    isFine() ? _fine->drawInFront(picture, x, y, distance) : _exact->drawInFront(picture, x, y, distance);
}

void SceneRenderer::widenColumns() {
    isFine() ? _fine->widenColumns() : _exact->widenColumns();
}

const std::vector<WallPlace> &SceneRenderer::drawnWalls() const {
    return isFine() ? _fine->drawnWalls() : _exact->drawnWalls();
}

const std::vector<int> &SceneRenderer::drawnObjects() const {
    return isFine() ? _fine->drawnObjects() : _exact->drawnObjects();
}

} // namespace reluva::jedi
