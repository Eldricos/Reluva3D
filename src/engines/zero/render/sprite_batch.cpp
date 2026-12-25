// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/render/sprite_batch.h"

#include "engines/zero/battle/vectors.h"

#include <algorithm>

namespace reluva::zero {

namespace {

constexpr size_t kSpritesInMesh = 1024;

gfx::Vertex cornerOf(const Sprite &sprite, size_t i) {
    gfx::Vertex out{};
    std::copy(sprite.corners[i].begin(), sprite.corners[i].end(), out.pos);
    std::copy(sprite.uv[i].begin(), sprite.uv[i].end(), out.uv);
    out.normal[1] = 1;
    for (size_t k = 0; k < 4; ++k)
        out.color[k] = uint8_t(std::clamp(sprite.colors[i / 2][k], 0.0f, 1.0f) * 255 + 0.5f);
    return out;
}

} // namespace

void Sprite::setCorners(const gfx::Vec3 &middle, const gfx::Vec3 &across, const gfx::Vec3 &along) {
    corners = {minus(plus(middle, along), across), plus(plus(middle, along), across),
               minus(minus(middle, along), across), plus(minus(middle, along), across)};
}

void Sprite::setLine(const gfx::Vec3 &from, const gfx::Vec3 &to, float width, const gfx::Vec3 &eye) {
    const gfx::Vec3 across = times(unit(cross(minus(to, from), minus(eye, from)), {}), width / 2);
    corners = {minus(from, across), plus(from, across), minus(to, across), plus(to, across)};
}

SpriteBatch::~SpriteBatch() {
    for (const gfx::MeshId mesh : _meshes)
        _renderer.destroyMesh(mesh);
}

Error SpriteBatch::meshAt(size_t index, gfx::MeshId &out) {
    while (_meshes.size() <= index) {
        std::vector<uint32_t> indices;
        for (uint32_t i = 0; i < kSpritesInMesh; ++i)
            for (const uint32_t corner : {0, 2, 1, 1, 2, 3})
                indices.push_back(i * 4 + corner);
        gfx::MeshId mesh = 0;
        if (Error err = _renderer.createMesh(std::vector<gfx::Vertex>(kSpritesInMesh * 4), indices, mesh))
            return err;
        _meshes.push_back(mesh);
    }
    out = _meshes[index];
    return Error::success();
}

Error SpriteBatch::draw(const gfx::Vec3 &eye, const Light &light) {
    std::vector<std::pair<float, const Sprite *>> order;
    order.reserve(_sprites.size());
    for (const Sprite &sprite : _sprites)
        order.emplace_back(length(minus(times(plus(sprite.corners[0], sprite.corners[3]), 0.5f), eye)), &sprite);
    std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) {
        if (a.second->blend != b.second->blend)
            return a.second->blend < b.second->blend;
        // Light added comes out the same in any order.
        if (a.second->blend == SpriteBlend::kAdditive)
            return a.second->texture < b.second->texture;
        return a.first > b.first;
    });

    Error result;
    for (size_t first = 0; first < order.size() && !result; first += kSpritesInMesh) {
        const size_t count = std::min(kSpritesInMesh, order.size() - first);
        gfx::MeshId mesh = 0;
        if ((result = meshAt(first / kSpritesInMesh, mesh)))
            break;
        std::vector<gfx::Vertex> vertices;
        vertices.reserve(count * 4);
        for (size_t i = 0; i < count; ++i)
            for (size_t corner = 0; corner < 4; ++corner)
                vertices.push_back(cornerOf(*order[first + i].second, corner));
        if ((result = _renderer.setMeshVertices(mesh, vertices)))
            break;
        for (size_t from = 0; from < count;) {
            const Sprite &sprite = *order[first + from].second;
            size_t to = from + 1;
            while (to < count && order[first + to].second->texture == sprite.texture &&
                   order[first + to].second->blend == sprite.blend)
                ++to;
            gfx::Shading shading = light.shading();
            shading.vertexColors = gfx::Shading::VertexColors::kTint;
            shading.ambientTop = shading.ambientBottom = {1, 1, 1};
            shading.sun = {};
            gfx::DrawCall call;
            call.mesh = mesh;
            call.firstIndex = uint32_t(from * 6);
            call.indexCount = uint32_t((to - from) * 6);
            call.texture = sprite.texture;
            call.shading = &shading;
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
            if (sprite.blend == SpriteBlend::kAdditive) {
                call.state.dst = gfx::Blend::kOne;
                shading.fogColor = {};
            }
            call.state.depthWrite = false;
            call.state.cull = gfx::Cull::kNone;
            _renderer.draw(call);
            from = to;
        }
    }
    _sprites.clear();
    return result;
}

} // namespace reluva::zero
