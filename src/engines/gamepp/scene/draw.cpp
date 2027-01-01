// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/scene/draw.h"

#include <algorithm>
#include <numeric>

namespace reluva::gamepp {

namespace {

constexpr size_t kLeastVertices = 4096;
// How far from the picture, either way, a flat stage's things can be.
constexpr float kFlatDepth = 10000;

gfx::Mat4 projection(const SceneView &view) {
    gfx::Mat4 m{};
    m[0] = 2 / view.width;
    m[5] = 2 * Scene::kAspect / view.width;
    if (view.flat) {
        m[10] = 0.5f / kFlatDepth;
        m[14] = 0.5f;
        m[15] = 1;
    } else {
        m[10] = view.farZ / (view.farZ - view.nearZ);
        m[14] = -view.nearZ * m[10];
        m[11] = 1; // the scene's z is ahead
    }
    return m;
}

uint8_t byteOf(float part) {
    return uint8_t(std::clamp(part, 0.0f, 1.0f) * 255 + 0.5f);
}

} // namespace

SceneRenderer::~SceneRenderer() {
    if (_mesh)
        _renderer.destroyMesh(_mesh);
    for (const auto &[what, id] : _made)
        if (id)
            _renderer.destroyTexture(id);
    for (const auto &[picture, id] : _pictures)
        _renderer.destroyTexture(id);
}

Error SceneRenderer::findPicture(const std::shared_ptr<const image::Image> &picture, gfx::TextureId &out) {
    const auto [it, isNew] = _pictures.try_emplace(picture, 0);
    if (isNew) {
        gfx::TextureParams params;
        params.mipmaps = false;
        if (Error err = _renderer.createTexture(picture->w, picture->h, picture->rgba.data(), params, it->second)) {
            _pictures.erase(it);
            return err;
        }
    }
    out = it->second;
    return Error::success();
}

Error SceneRenderer::findTexture(const SceneBatch &batch, gfx::TextureId &out) {
    out = 0;
    if (batch.picture)
        return findPicture(batch.picture, out);
    if (batch.texture.empty())
        return Error::success();
    const Reading reading = batch.brightAsAlpha ? Reading::kBrightAsAlpha
                            : batch.darkAsAlpha ? Reading::kDarkAsAlpha
                            : batch.keyed       ? Reading::kKeyed
                                                : Reading::kPlain;
    const auto [it, isNew] = _made.try_emplace({batch.texture, reading}, 0);
    if (isNew) {
        const image::Image *source = _textures.find(batch.texture);
        if (!source)
            return Error::success();
        std::vector<uint8_t> pixels = source->rgba;
        for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
            uint8_t *p = pixels.data() + i;
            if (reading == Reading::kBrightAsAlpha) {
                p[3] = std::max({p[0], p[1], p[2]});
                p[0] = p[1] = p[2] = 255;
            } else if (reading == Reading::kDarkAsAlpha) {
                p[3] = uint8_t(255 - std::max({p[0], p[1], p[2]}));
                p[0] = p[1] = p[2] = 0;
            } else if (reading == Reading::kKeyed && p[0] == 255 && p[1] == 0 && p[2] == 255) {
                p[0] = p[2] = p[3] = 0;
            }
        }
        gfx::TextureParams params;
        params.mipmaps = false;
        if (Error err = _renderer.createTexture(source->w, source->h, pixels.data(), params, it->second))
            return err;
    }
    out = it->second;
    return Error::success();
}

Error SceneRenderer::fillMesh(const std::vector<SceneView> &views) {
    std::vector<gfx::Vertex> vertices;
    for (const SceneView &view : views)
        for (const SceneBatch &batch : view.batches)
            for (const SceneVertex &v : batch.vertices) {
                gfx::Vertex &to = vertices.emplace_back();
                std::copy_n(v.place.begin(), 3, to.pos);
                std::copy_n(v.uv.begin(), 2, to.uv);
                to.uv2[0] = v.clear;
                for (size_t k = 0; k < 4; ++k)
                    to.color[k] = byteOf(v.colour[k]);
            }
    if (_mesh && vertices.size() <= _vertices.size()) {
        std::copy(vertices.begin(), vertices.end(), _vertices.begin());
        return _renderer.setMeshVertices(_mesh, _vertices);
    }
    size_t room = std::max(kLeastVertices, _vertices.size());
    while (room < vertices.size())
        room *= 2;
    vertices.resize(room);
    _vertices = std::move(vertices);
    std::vector<uint32_t> indices(room - room % 3);
    std::iota(indices.begin(), indices.end(), 0u);
    if (_mesh)
        _renderer.destroyMesh(_mesh);
    _mesh = 0;
    return _renderer.createMesh(_vertices, indices, _mesh);
}

Error SceneRenderer::draw(const std::vector<SceneView> &views) {
    if (Error err = fillMesh(views))
        return err;
    _renderer.beginFrame(gfx::identity(), {}, {});
    uint32_t first = 0;
    Error failed;
    for (const SceneView &view : views) {
        _renderer.setView(projection(view), {});
        _renderer.clearDepth(); // each stage is over those before it
        for (const SceneBatch &batch : view.batches) {
            gfx::DrawCall call;
            call.mesh = _mesh;
            call.firstIndex = first;
            call.indexCount = uint32_t(batch.vertices.size());
            first += call.indexCount;
            if (Error err = findTexture(batch, call.texture)) {
                failed = err;
                continue;
            }
            call.rgbSource = gfx::ColorSource::kVertex;
            call.alphaSource = gfx::ColorSource::kVertex;
            call.state.cull = gfx::Cull::kNone; // the scene leaves out what's turned away
            call.vertexFog = true;
            if (!batch.adds)
                call.tableFogColor = {view.fog[0], view.fog[1], view.fog[2]};
            if (batch.keyed)
                call.state.alphaTest = gfx::AlphaTest::kGe128;
            if (batch.blended) {
                call.state.src = gfx::Blend::kSrcAlpha;
                call.state.dst = batch.adds ? gfx::Blend::kOne : gfx::Blend::kOneMinusSrcAlpha;
                call.state.depthWrite = false;
            }
            if (call.indexCount)
                _renderer.draw(call);
        }
    }
    _renderer.endFrame(nullptr);
    std::erase_if(_pictures, [this](const auto &p) {
        if (p.first.use_count() > 1)
            return false;
        _renderer.destroyTexture(p.second);
        return true;
    });
    return failed;
}

} // namespace reluva::gamepp
