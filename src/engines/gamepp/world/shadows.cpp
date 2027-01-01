// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/shadows.h"

#include "engines/gamepp/script/angles.h"
#include "engines/gamepp/world/landscapes.h"

namespace reluva::gamepp {

namespace {

constexpr uint32_t kMostPictures = 64; // the game has three
// How high over the ground something is: it has all of its shadow up to the
// first, and none from the second.
constexpr float kAllBelow = 50;
constexpr float kNoneFrom = 200;
constexpr float kLessAUnit = 1.0f / (kNoneFrom - kAllBelow);
constexpr float kCloser = 0.02f; // of the way to the camera, to be over the ground
constexpr float kWider = 2;      // than the box

// Its middle and then its corners, in turn (0x6a4920).
std::array<SceneVertex, 5> cornersOf(const Shadows::Shadow &shadow, float fade, const HeightMap &ground,
                                     const Model::Vec3 &camera) {
    const std::array<float, 9> turn = turned(0, 0, shadow.yaw);
    const auto corner = [&](float x, float z, std::array<float, 2> uv) {
        x *= kWider;
        z *= kWider;
        SceneVertex v{.uv = uv, .colour = shadow.colour};
        v.colour[3] *= fade;
        v.place[0] = turn[0] * x + turn[6] * z + shadow.place[0];
        v.place[2] = turn[2] * x + turn[8] * z + shadow.place[2];
        v.place[1] = groundHeight(ground, v.place[0], v.place[2]);
        for (size_t i = 0; i < 3; ++i)
            v.place[i] += (camera[i] - v.place[i]) * kCloser;
        return v;
    };
    return {corner(0, 0, {0.5f, 0.5f}), corner(shadow.least[0], shadow.most[1], {0, 1}),
            corner(shadow.most[0], shadow.most[1], {1, 1}), corner(shadow.most[0], shadow.least[1], {1, 0}),
            corner(shadow.least[0], shadow.least[1], {0, 0})};
}

} // namespace

void Shadows::setPicture(uint32_t number, const std::string &name) {
    if (number >= kMostPictures)
        return;
    if (_pictures.size() <= number)
        _pictures.resize(number + 1);
    _pictures[number] = name;
}

// 0x6a2b10
void Shadows::add(const Shadow &shadow) {
    if (_drawn)
        _shadows.clear();
    _drawn = false;
    _shadows.push_back(shadow);
}

void Shadows::draw(Scene &scene, const HeightMap *ground) {
    if (_stage < 0)
        return;
    _drawn = true;
    std::vector<SceneBatch> &drawn = scene.stage(_stage).drawn;
    drawn.clear();
    if (!ground)
        return;
    const Model::Vec3 camera = scene.cameraOf(_stage).place;
    for (uint32_t picture = 0; picture < _pictures.size(); ++picture) {
        SceneBatch batch{.texture = _pictures[picture], .blended = true};
        for (const Shadow &s : _shadows) {
            if (s.picture != picture || !s.shown)
                continue;
            const float above = s.place[1] - groundHeight(*ground, s.place[0], s.place[2]);
            if (above >= kNoneFrom)
                continue;
            const float fade = above < kAllBelow ? 1 : 1 - (above - kAllBelow) * kLessAUnit;
            const std::array<SceneVertex, 5> corners = cornersOf(s, fade, *ground, camera);
            for (size_t i = 1; i < corners.size(); ++i)
                for (const SceneVertex &v : {corners[0], corners[i], corners[i % 4 + 1]})
                    batch.vertices.push_back(v);
        }
        if (!batch.vertices.empty())
            drawn.push_back(std::move(batch));
    }
}

} // namespace reluva::gamepp
