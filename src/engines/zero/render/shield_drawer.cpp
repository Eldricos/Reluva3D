// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/shield_drawer.h"

#include "common/maths.h"
#include "engines/zero/battle/vectors.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace reluva::zero {

ShieldDrawer::~ShieldDrawer() {
    if (_ball)
        _renderer.destroyMesh(_ball);
}

float ShieldDrawer::shown(const EffectShield &shield, float was, bool on, float seconds) {
    const float time = on ? shield.turnOnTime : -shield.turnOffTime;
    return time == 0 ? float(on) : std::clamp(was + seconds / time, 0.0f, 1.0f);
}

Error ShieldDrawer::makeBall() {
    constexpr uint32_t kAround = 24;
    constexpr uint32_t kUp = 12;
    std::vector<gfx::Vertex> vertices;
    std::vector<uint32_t> indices;
    for (uint32_t row = 0; row <= kUp; ++row) {
        const float down = std::numbers::pi_v<float> * float(row) / float(kUp);
        for (uint32_t column = 0; column <= kAround; ++column) {
            const float way = 2 * std::numbers::pi_v<float> * float(column) / float(kAround);
            gfx::Vertex vertex{};
            vertex.pos[0] = vertex.normal[0] = maths::sin(down) * maths::sin(way);
            vertex.pos[1] = vertex.normal[1] = maths::cos(down);
            vertex.pos[2] = vertex.normal[2] = maths::sin(down) * maths::cos(way);
            vertex.uv[0] = 2 * float(column) / float(kAround);
            vertex.uv[1] = float(row) / float(kUp);
            vertices.push_back(vertex);
            const uint32_t at = row * (kAround + 1) + column;
            if (row < kUp && column < kAround)
                for (const uint32_t corner : {at, at + kAround + 1, at + 1, at + 1, at + kAround + 1, at + kAround + 2})
                    indices.push_back(corner);
        }
    }
    _indices = uint32_t(indices.size());
    return _renderer.createMesh(vertices, indices, _ball);
}

void ShieldDrawer::draw(const EffectShield &shield, size_t file, const gfx::Mat4 &place, float shows,
                        const Light &light, bool inside) {
    if (shows <= 0)
        return;
    if (!_ball)
        if (Error err = makeBall()) {
            _assets.report("shield: " + err.message);
            return;
        }
    gfx::Shading shading = light.shading();
    shading.ambientTop = shading.ambientBottom = {1, 1, 1};
    shading.sun = {};
    shading.fogColor = {};
    gfx::DrawCall call;
    call.mesh = _ball;
    call.indexCount = _indices;
    call.texture = _assets.texture(shield.texture, file);
    call.shading = &shading;
    call.color = shield.color;
    call.color[3] *= shows;
    const float down = shield.scrollRate * light.seconds;
    call.preRow1 = {0, 1, down - std::floor(down)};
    call.model = frameOf(times(axisOf(place, 0), shield.radius), times(axisOf(place, 1), shield.height),
                         times(axisOf(place, 2), shield.radius), originOf(place));
    call.state.src = gfx::Blend::kSrcAlpha;
    call.state.dst = gfx::Blend::kOne;
    call.state.depthWrite = false;
    call.state.cull = inside ? gfx::Cull::kFront : gfx::Cull::kBack;
    _renderer.draw(call);
}

} // namespace reluva::zero
