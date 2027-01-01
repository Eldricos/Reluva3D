// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/render/area_view.h"

#include "common/fs.h"

#include <algorithm>
#include <string>
#include <utility>

namespace reluva::odyssey {

namespace {

// The most shadow-volume vertices a frame (drawShadows).
constexpr size_t kMostVolume = 300000;

} // namespace

void AreaView::release() {
    if (_volumeMesh)
        _renderer.destroyMesh(_volumeMesh);
    if (_shadeMesh)
        _renderer.destroyMesh(_shadeMesh);
    _volumeMesh = _shadeMesh = 0;
    _volumeRoom = 0;
}

AreaViewDrawn AreaView::draw(const Area &area, const gfx::Mat4 &viewProj, const gfx::Vec3 &eye,
                             const gfx::Vec3 &forward, float time, const AreaViewOptions &options,
                             const std::vector<Area::Placed> &more) {
    const Area::Fog &fog = area.fog();
    const bool fogged = options.fog && fog.far > 0;
    // What's past the rooms is in the fog too (guessed).
    _renderer.beginFrame(
        viewProj, eye,
        fogged ? Color{uint8_t(fog.color[0] * 255), uint8_t(fog.color[1] * 255), uint8_t(fog.color[2] * 255)}
               : Color{20, 22, 30});
    AreaViewDrawn drawn;
    drawn.inside = area.roomAt(eye);
    const std::vector<std::string> *seen =
        options.visibility && drawn.inside ? area.visibility().seenFrom(drawn.inside->name) : nullptr;
    DrawOptions roomOptions;
    roomOptions.lit = false;
    roomOptions.reflections = options.reflections;
    if (fogged) {
        roomOptions.fogColor = fog.color;
        roomOptions.fogNear = fog.near;
        roomOptions.fogFar = fog.far;
    }
    roomOptions.time = time;
    const auto axes = cameraAxes(forward);
    roomOptions.cameraRight = axes[0];
    roomOptions.cameraUp = axes[1];
    DrawOptions objectOptions;
    objectOptions.time = time;
    objectOptions.cameraRight = axes[0];
    objectOptions.cameraUp = axes[1];
    objectOptions.reflections = options.reflections;
    objectOptions.fogColor = roomOptions.fogColor;
    objectOptions.fogNear = roomOptions.fogNear;
    objectOptions.fogFar = roomOptions.fogFar;
    for (const Area::Room &r : area.rooms()) {
        if (!r.model)
            continue;
        if (options.visibility && drawn.inside && &r != drawn.inside &&
            (!seen || std::none_of(seen->begin(), seen->end(),
                                   [&](const std::string &s) { return fs::toLower(s) == fs::toLower(r.name); })))
            continue;
        ++drawn.rooms;
        // A room with no lightmaps is lit as the models are.
        roomOptions.lit = !r.lightmapped;
        r.model->pose(-1, time);
        r.model->draw(_renderer, placement(r.position, 0.0f), roomOptions);
    }
    // The creatures after the shadows they cast, so the shadows fall
    // on the rooms, doors and placeables only (guessed).
    const auto drawObjects = [&](bool creatures) {
        for (const std::vector<Area::Placed> *list : {&area.placed(), &more})
            for (const Area::Placed &p : *list) {
                if (p.creature != creatures || !p.model)
                    continue;
                p.model->pose(p.animation, p.animationTime >= 0 ? p.animationTime : time, p.look);
                if (p.talk && !p.head)
                    p.model->poseFace(*p.talk, p.mouth.from, p.mouth.to, p.mouth.blend);
                objectOptions.lighting = &p.lighting;
                objectOptions.texture = &p.texture;
                p.model->draw(_renderer, p.place, objectOptions);
                if (p.head) {
                    p.head->pose(p.head->findAnimation("pause1"), time);
                    if (p.talk)
                        p.head->poseFace(*p.talk, p.mouth.from, p.mouth.to, p.mouth.blend);
                    objectOptions.texture = nullptr;
                    p.head->draw(_renderer, gfx::multiply(p.place, p.model->nodeMatrix(p.hook)), objectOptions);
                }
            }
    };
    if (options.objects) {
        drawObjects(false);
        if (options.shadows && _renderer.hasStencil())
            drawShadows(area, more, eye, forward, axes, time);
        drawObjects(true);
    }
    if (options.grass)
        for (const Area::WalkmeshMesh &g : area.grass()) {
            gfx::DrawCall call;
            call.mesh = g.mesh;
            call.indexCount = g.indices;
            call.texture = area.grassTexture();
            // Lit by the area's ambient, doubled (guessed): the ARE's
            // Grass_Ambient and Grass_Diffuse are 0 in every area.
            call.color = {std::min(1.0f, area.ambient()[0] * 2), std::min(1.0f, area.ambient()[1] * 2),
                          std::min(1.0f, area.ambient()[2] * 2), 1};
            call.state.cull = gfx::Cull::kNone;
            call.state.alphaTest = gfx::AlphaTest::kGe128;
            call.fogColor = roomOptions.fogColor;
            call.fogNear = roomOptions.fogNear;
            call.fogFar = roomOptions.fogFar;
            _renderer.draw(call);
        }
    if (options.walkmeshes)
        for (const Area::WalkmeshMesh &w : area.walkmeshes()) {
            gfx::DrawCall call;
            call.mesh = w.mesh;
            call.indexCount = w.indices;
            call.rgbSource = gfx::ColorSource::kVertex;
            call.alphaSource = gfx::ColorSource::kVertex;
            call.state.cull = gfx::Cull::kNone;
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
            call.state.depthWrite = false;
            call.state.depthBias = true;
            _renderer.draw(call);
        }
    return drawn;
}

// The objects' shadows: their volumes counted in the stencil, then a
// quad just before the eye darkening what they cover, by half
// (guessed). The volumes end 5 cm under each object's feet (guessed:
// the game stops its volumes at a plane, drawing.md).
void AreaView::drawShadows(const Area &area, const std::vector<Area::Placed> &more, const gfx::Vec3 &eye,
                           const gfx::Vec3 &forward, const std::array<gfx::Vec3, 2> &axes, float time) {
    using Mode = gfx::Renderer3D::StencilMode;
    _volume.clear();
    // Only creatures (guessed): their models have meshes that cast and
    // aren't drawn, made for it (drawing.md); doors cast on themselves.
    // The nearest first, until the volumes hold kMostVolume vertices:
    // much more than that crashed Mesa's software Vulkan (seen).
    std::vector<std::pair<float, const Area::Placed *>> casters;
    for (const std::vector<Area::Placed> *list : {&area.placed(), &more})
        for (const Area::Placed &p : *list)
            if (p.creature && p.model && p.lighting.casts) {
                const float dx = p.place[12] - eye[0];
                const float dy = p.place[13] - eye[1];
                const float dz = p.place[14] - eye[2];
                casters.emplace_back(dx * dx + dy * dy + dz * dz, &p);
            }
    std::stable_sort(casters.begin(), casters.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &[distance, caster] : casters) {
        if (_volume.size() >= kMostVolume)
            break;
        const Area::Placed &p = *caster;
        const float floor = p.place[14] - 0.05f;
        // Posed again: a model is shared by all it's placed as.
        p.model->pose(p.animation, p.animationTime >= 0 ? p.animationTime : time, p.look);
        p.model->shadowVolume(p.place, p.lighting.shadowFrom, floor, _volume);
        if (p.head)
            p.head->shadowVolume(gfx::multiply(p.place, p.model->nodeMatrix(p.hook)), p.lighting.shadowFrom, floor,
                                 _volume);
    }
    if (_volume.empty())
        return;
    // Both meshes filled before either is drawn: an upload after a big
    // volume's draw is what crashed Mesa's software Vulkan (seen).
    std::vector<gfx::Vertex> quad(4);
    for (int corner = 0; corner < 4; ++corner) {
        const float sx = (corner & 1) ? 1.0f : -1.0f;
        const float sy = corner >= 2 ? 1.0f : -1.0f;
        for (size_t k = 0; k < 3; ++k)
            quad[size_t(corner)].pos[k] = eye[k] + forward[k] * 0.2f + axes[0][k] * sx + axes[1][k] * sy;
    }
    if (!_shadeMesh && _renderer.createMesh(quad, {0, 1, 3, 0, 3, 2}, _shadeMesh))
        _shadeMesh = 0;
    const bool shade = _shadeMesh && !_renderer.setMeshVertices(_shadeMesh, quad);

    if (_volume.size() > _volumeRoom) {
        if (_volumeMesh)
            _renderer.destroyMesh(_volumeMesh);
        _volumeMesh = 0;
        _volumeRoom = std::max(_volume.size(), _volumeRoom * 2);
        std::vector<uint32_t> indices(_volumeRoom);
        for (size_t i = 0; i < indices.size(); ++i)
            indices[i] = uint32_t(i);
        if (_renderer.createMesh(std::vector<gfx::Vertex>(_volumeRoom), indices, _volumeMesh)) {
            _volumeMesh = 0;
            _volumeRoom = 0;
            return;
        }
    }
    const size_t count = _volume.size();
    _volume.resize(_volumeRoom);
    if (_renderer.setMeshVertices(_volumeMesh, _volume))
        return;
    gfx::DrawCall volume;
    volume.mesh = _volumeMesh;
    volume.indexCount = uint32_t(count);
    volume.state.src = gfx::Blend::kZero;
    volume.state.dst = gfx::Blend::kOne;
    volume.state.depthWrite = false;
    volume.state.cull = gfx::Cull::kNone;
    _renderer.setStencilMode(Mode::kVolume);
    _renderer.draw(volume);

    if (shade) {
        gfx::DrawCall darken;
        darken.mesh = _shadeMesh;
        darken.indexCount = 6;
        darken.color = {0, 0, 0, 1 - area.shadowOpacity()};
        darken.state.src = gfx::Blend::kSrcAlpha;
        darken.state.dst = gfx::Blend::kOneMinusSrcAlpha;
        darken.state.depthTest = false;
        darken.state.depthWrite = false;
        darken.state.cull = gfx::Cull::kNone;
        _renderer.setStencilMode(Mode::kShadowed);
        _renderer.draw(darken);
    }
    _renderer.setStencilMode(Mode::kNone);
}

} // namespace reluva::odyssey
