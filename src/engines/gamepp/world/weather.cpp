// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/weather.h"

#include "common/random.h"
#include "engines/gamepp/scene/shape.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr int32_t kMostFlakes = 1024; // 0x5ed63f
constexpr uint32_t kAngles = 1000;    // that one which spins can begin with

} // namespace

void Weather::setVelocity(const Model::Vec3 &velocity, int32_t spin) {
    _velocity = velocity;
    _spin = spin;
}

// 0x5eeb10
void Weather::setCount(std::mt19937 &generator, int32_t count) {
    const auto wanted = size_t(std::clamp(count, 0, kMostFlakes));
    if (wanted < _flakes.size())
        _flakes.resize(wanted);
    while (_flakes.size() < wanted) {
        Flake f;
        for (float &at : f.place)
            at = random::between(generator, -_half, _half);
        f.before = f.place;
        if (_spin)
            f.angle = f.angleBefore = int32_t(random::below(generator, kAngles));
        _flakes.push_back(f);
    }
}

// 0x5ee1d0
void Weather::update() {
    for (Flake &f : _flakes) {
        f.before = f.place;
        for (size_t k = 0; k < f.place.size(); ++k) {
            f.place[k] += _velocity[k];
            // Where it was moves with it, so that it's not drawn on its way across.
            const float round = f.place[k] < -_half ? 2 * _half : f.place[k] > _half ? -2 * _half : 0;
            f.place[k] += round;
            f.before[k] += round;
        }
        f.angleBefore = f.angle;
        f.angle += _spin;
    }
}

// 0x5ed850
void Weather::draw(Scene &scene, float part) const {
    if (!_shown || _stage < 0 || _flakes.empty() || _half <= 0)
        return;
    const Placed camera = scene.cameraOf(_stage);
    SceneBatch batch;
    batch.texture = _picture;
    batch.blended = true;
    batch.adds = isAdded(_picture);
    for (const Flake &f : _flakes) {
        SceneVertex middle{.colour = _colour};
        for (size_t k = 0; k < 3; ++k) {
            const float least = camera.place[k] - _half;
            const float at = std::fmod((f.place[k] - f.before[k]) * part + f.before[k] - least, 2 * _half);
            middle.place[k] = least + (at < 0 ? at + 2 * _half : at);
        }
        const auto angle = int32_t(float(f.angle - f.angleBefore) * part + float(f.angleBefore));
        const auto corners = spriteCorners(_size, _size, angle);
        for (const size_t i : {0, 1, 2, 2, 1, 3}) {
            SceneVertex v = middle;
            const Model::Vec3 beside = camera.turned({corners[i][0], corners[i][1], 0});
            for (size_t k = 0; k < 3; ++k)
                v.place[k] += beside[k];
            v.uv = {i % 2 ? 1.0f : 0.0f, i / 2 ? 1.0f : 0.0f};
            batch.vertices.push_back(v);
        }
    }
    scene.stage(_stage).drawn.push_back(std::move(batch));
}

} // namespace reluva::gamepp
