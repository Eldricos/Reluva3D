// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/client/scene_drawer.h"

#include "engines/idtech3/raven/effects.h"

#include "common/fs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace reluva::idtech3 {

namespace {
constexpr float kPi = 3.14159265358979f;
// Shadow mode 2: how dark what the volumes count is drawn (0x4807b4;
// stvoyHM.exe 0x479734).
constexpr float kShadowed = 0.6f;
} // namespace

int32_t readInt(const std::vector<uint8_t> &bytes, size_t at) {
    int32_t v = 0;
    if (at + 4 <= bytes.size())
        std::memcpy(&v, &bytes[at], 4);
    return v;
}

float readFloat(const std::vector<uint8_t> &bytes, size_t at) {
    return Qvm::asFloat(readInt(bytes, at));
}

gfx::Vec3 readVec(const std::vector<uint8_t> &bytes, size_t at) {
    return {readFloat(bytes, at), readFloat(bytes, at + 4), readFloat(bytes, at + 8)};
}

void SceneDrawer::setHandles(const Handles &handles) {
    if (handles.shaders != _handles.shaders) {
        Caches &mine = _others[_handles.shaders];
        mine.modelIds = std::move(_modelIds);
        mine.pictureMaterials = std::move(_pictureMaterials);
        mine.effectMaterials = std::move(_effectMaterials);
        Caches &theirs = _others[handles.shaders];
        _modelIds = std::move(theirs.modelIds);
        _pictureMaterials = std::move(theirs.pictureMaterials);
        _effectMaterials = std::move(theirs.effectMaterials);
        theirs = Caches{};
    }
    _handles = handles;
}

SceneDrawer::~SceneDrawer() {
    for (const auto &generation : _images)
        for (gfx::TextureId t : generation)
            _r.destroyTexture(t);
}

void SceneDrawer::newFrame() {
    for (gfx::TextureId t : _images.back())
        _r.destroyTexture(t);
    for (size_t i = _images.size() - 1; i > 0; --i)
        _images[i] = std::move(_images[i - 1]);
    _images[0].clear();
}

void SceneDrawer::drawImage(const uint8_t *rgba, int cols, int rows, float x, float y, float w, float h, int screenW,
                            int screenH) {
    if (!rgba || cols <= 0 || rows <= 0)
        return;
    gfx::TextureParams params;
    params.clamp = true;
    params.mipmaps = false;
    gfx::TextureId texture = 0;
    if (_r.createTexture(cols, rows, rgba, params, texture) || !texture)
        return;
    _images[0].push_back(texture);
    std::vector<gfx::Vertex> vertices(4);
    const float xs[4] = {x, x + w, x + w, x};
    const float ys[4] = {y, y, y + h, y + h};
    const float us[4] = {0, 1, 1, 0};
    const float vs[4] = {0, 0, 1, 1};
    for (int i = 0; i < 4; ++i) {
        vertices[size_t(i)].pos[0] = xs[i];
        vertices[size_t(i)].pos[1] = ys[i];
        vertices[size_t(i)].uv[0] = us[i];
        vertices[size_t(i)].uv[1] = vs[i];
        vertices[size_t(i)].normal[2] = 1;
        std::memset(vertices[size_t(i)].color, 255, 4);
    }
    gfx::MeshId mesh = 0;
    if (_r.createMesh(vertices, {0, 1, 2, 0, 2, 3}, mesh) || !mesh)
        return;
    gfx::Mat4 ortho{};
    ortho[0] = 2.0f / float(screenW);
    ortho[5] = -2.0f / float(screenH);
    ortho[10] = 1;
    ortho[12] = -1;
    ortho[13] = 1;
    ortho[15] = 1;
    _r.setViewport(0, 0, 0, 0);
    _r.setDepthRange(1);
    _r.setView(ortho, {0, 0, 0});
    gfx::DrawCall call;
    call.mesh = mesh;
    call.indexCount = 6;
    call.texture = texture;
    call.state.depthTest = false;
    call.state.depthWrite = false;
    call.state.cull = gfx::Cull::kNone;
    _r.draw(call);
    _r.destroyMesh(mesh);
}

void SceneDrawer::reset() {
    _others.clear();
    _modelIds.clear();
    _pictureMaterials.clear();
    _effectMaterials.clear();
    _beamMaterial = -2;
    _placed.clear();
    _effects.clear();
    _lights.clear();
    _unloadable.clear();
    _otherEntities = 0;
}

int SceneDrawer::beamMaterial() {
    // Quake III's beam has no shader: the renderer's white image added to
    // what's behind it, in red.
    if (_beamMaterial == -2) {
        std::vector<ShaderDef> defs;
        _beamMaterial = -1;
        if (!parseShaderFile("beam\n{\ncull none\n{\nmap $whiteimage\nblendFunc GL_ONE GL_ONE\nrgbGen entity\n}\n}\n",
                             "beam", defs) &&
            !defs.empty())
            _beamMaterial = _shaders.material(defs[0], Lighting::kEffect);
    }
    return _beamMaterial;
}

const std::string &SceneDrawer::name(const HandleTable *table, int32_t handle) {
    static const std::string kNone;
    return table ? table->name(handle) : kNone;
}

int SceneDrawer::material(std::vector<int> &cache, int32_t handle, Lighting lighting) {
    // (A handle from the program: none past those registered.)
    if (handle <= 0 || !_handles.shaders || size_t(handle) > _handles.shaders->size() + 1)
        return -1;
    if (size_t(handle) >= cache.size())
        cache.resize(size_t(handle) + 1, -2);
    int &m = cache[size_t(handle)];
    if (m == -2)
        m = _shaders.material(name(_handles.shaders, handle), lighting);
    return m;
}

void SceneDrawer::drawPictures(const std::vector<Picture> &pictures, size_t first, size_t last, int screenW,
                               int screenH, float time) {
    drawQuads(pictures, first, last, screenW, screenH, time, [this](int32_t handle) {
        return material(_pictureMaterials, handle,
                        _handles.shaders && _handles.shaders->mipmapped(handle) ? Lighting::kTwoDMipmapped
                                                                                : Lighting::kTwoD);
    });
}

void SceneDrawer::drawMaterialPictures(const std::vector<Picture> &pictures, int screenW, int screenH, float time) {
    drawQuads(pictures, 0, pictures.size(), screenW, screenH, time, [](int32_t m) { return int(m); });
}

void SceneDrawer::drawQuads(const std::vector<Picture> &pictures, size_t first, size_t last, int screenW, int screenH,
                            float time, const std::function<int(int32_t)> &materialOf) {
    last = std::min(last, pictures.size());
    if (first >= last)
        return;
    // Every picture a quad in one mesh, in the program's screen.
    std::vector<gfx::Vertex> vertices;
    std::vector<uint32_t> indices;
    vertices.reserve((last - first) * 4);
    indices.reserve((last - first) * 6);
    for (size_t n = first; n < last; ++n) {
        const auto &p = pictures[n];
        const auto base = uint32_t(vertices.size());
        uint8_t rgba[4];
        for (int i = 0; i < 4; ++i)
            rgba[i] = uint8_t(std::clamp(p.color[size_t(i)], 0.0f, 1.0f) * 255.0f + 0.5f);
        float xs[4] = {p.x, p.x + p.w, p.x + p.w, p.x};
        float ys[4] = {p.y, p.y, p.y + p.h, p.y + p.h};
        if (p.angle != 0) {
            // Turned about the top-right corner: the corners' offsets from
            // it, rotated.
            const float a = p.angle * 3.14159265358979f / 180.0f;
            const float c = std::cos(a);
            const float s = std::sin(a);
            const float px = p.x + p.w;
            const float py = p.y;
            for (int i = 0; i < 4; ++i) {
                const float dx = xs[i] - px;
                const float dy = ys[i] - py;
                xs[i] = px + c * dx - s * dy;
                ys[i] = py + s * dx + c * dy;
            }
        }
        const float ss[4] = {p.s1, p.s2, p.s2, p.s1};
        const float ts[4] = {p.t1, p.t1, p.t2, p.t2};
        for (int i = 0; i < 4; ++i) {
            gfx::Vertex v{};
            v.pos[0] = xs[i];
            v.pos[1] = ys[i];
            v.uv[0] = ss[i];
            v.uv[1] = ts[i];
            v.normal[2] = 1;
            std::memcpy(v.color, rgba, 4);
            vertices.push_back(v);
        }
        for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u})
            indices.push_back(base + i);
    }
    gfx::MeshId mesh = 0;
    if (_r.createMesh(vertices, indices, mesh) || !mesh)
        return;
    // The screen to clip space: x right, y down, as the programs count.
    gfx::Mat4 ortho{};
    ortho[0] = 2.0f / float(screenW);
    ortho[5] = -2.0f / float(screenH);
    ortho[10] = 1;
    ortho[12] = -1;
    ortho[13] = 1;
    ortho[15] = 1;
    _r.setViewport(0, 0, 0, 0);
    _r.setDepthRange(1);
    _r.setView(ortho, {0, 0, 0});
    for (size_t n = first; n < last; ++n) {
        const int m = materialOf(pictures[n].shader);
        if (m < 0 || _shaders.get(m).skip)
            continue;
        gfx::DrawCall call;
        call.mesh = mesh;
        call.firstIndex = uint32_t((n - first) * 6);
        call.indexCount = 6;
        _shaders.draw(m, call, 0, time);
    }
    _r.destroyMesh(mesh);
}

void SceneDrawer::drawView(const Scene &scene, const View &view, int screenW, int screenH, float time, bool firstView,
                           WorldRenderer *world, const LightGrid *grid, bool dynamicLights) {
    const std::vector<uint8_t> &refdef = view.refdef;
    _mainRefdef = refdef;
    _shaders.setDeformTexts(view.texts ? *view.texts : ravenDeformTexts());
    _models.setCamera(readVec(refdef, 48), readVec(refdef, 60), readVec(refdef, 36), false);
    const bool withWorld = world && !(readInt(refdef, 76) & kNoWorldModel);
    // The goggles as the program set them for this view.
    _goggles = view.laGoggles && _gogglesFog;
    if (world)
        world->setGoggles(_goggles ? &*_gogglesFog : nullptr);
    // refdef_t: fov y at 20, the eye at 24, the axes from 36: forward,
    // left, up.
    _eye = readVec(refdef, 24);
    const gfx::Vec3 forward = readVec(refdef, 36);
    const gfx::Vec3 up = readVec(refdef, 60);
    // Where on the screen (x, y, width, height in the program's screen):
    // smaller with a smaller screen size setting, a box in a menu, or past
    // the screen's edges (Jedi Outcast's opening crawl), only the part on
    // it drawn. Across, the game's fov_x widened as much as the frame is
    // wider than the program's screen, so a wide window sees more.
    const int frameW = _r.width();
    const int frameH = _r.height();
    float x = 0;
    float y = 0;
    float w = float(screenW);
    float h = float(screenH);
    if (const int32_t rw = readInt(refdef, 8), rh = readInt(refdef, 12); rw > 0 && rh > 0) {
        x = float(readInt(refdef, 0));
        y = float(readInt(refdef, 4));
        w = float(rw);
        h = float(rh);
    }
    const float x0 = std::max(x, 0.0f);
    const float x1 = std::min(x + w, float(screenW));
    const float y0 = std::max(y, 0.0f);
    const float y1 = std::min(y + h, float(screenH));
    if (x1 <= x0 || y1 <= y0)
        return;
    const float widen = float(frameW) * float(screenH) / (float(std::max(frameH, 1)) * float(screenW));
    const float ty = std::tan(std::clamp(readFloat(refdef, 20), 1.0f, 170.0f) * kPi / 360.0f);
    const float fovX = readFloat(refdef, 16);
    const float tx = (fovX > 0 && fovX < 180 ? std::tan(fovX * kPi / 360.0f) : ty * w / h) * widen;
    const float cx = x + w / 2;
    const float cy = y + h / 2;
    const int vx = int(x0 * float(frameW) / float(screenW));
    const int vy = int(y0 * float(frameH) / float(screenH));
    const int vw = std::max(1, int(x1 * float(frameW) / float(screenW)) - vx);
    const int vh = std::max(1, int(y1 * float(frameH) / float(screenH)) - vy);
    const gfx::Mat4 viewProj = gfx::multiply(gfx::frustum((x0 - cx) / (w / 2) * tx, (x1 - cx) / (w / 2) * tx,
                                                          (cy - y1) / (h / 2) * ty, (cy - y0) / (h / 2) * ty, 4, 32768),
                                             gfx::lookAlong(_eye, forward, up));
    if (!firstView)
        _r.clearDepth();
    _viewProj = viewProj;
    _layersView = {viewProj, _eye};
    _viewport = {vx, vy, vw, vh};
    _r.setView(viewProj, _eye);
    _r.setViewport(vx, vy, vw, vh);
    // The view's dynamic lights (shots, explosions): on the level's solid
    // surfaces, and in the models' lighting.
    _lights.clear();
    for (size_t i = view.firstLight; dynamicLights && i < view.firstLight + view.lightCount; ++i)
        if (i < scene.lights.size() && scene.lights[i].radius > 0)
            _lights.push_back({scene.lights[i].origin, scene.lights[i].radius, scene.lights[i].color});
    // Without the level, models are lit as the original lights them then:
    // evenly, from above (an empty light grid's answer).
    static const LightGrid kNoLevel;
    placeEntities(scene, view, withWorld && grid ? *grid : kNoLevel, time);
    if (withWorld) {
        // Only the level's surfaces that can be seen from the eye, past the
        // doors the area mask (refdef_t's last 32 bytes, from 80) closes.
        std::array<uint8_t, 32> areaMask{};
        if (refdef.size() >= 112)
            std::copy(refdef.begin() + 80, refdef.begin() + 112, areaMask.begin());
        world->setView(0, _eye, areaMask, viewProj);
        world->setCamera(readVec(refdef, 48), up, forward, false);
        world->surfaceSpriteFrame(readInt(refdef, 72), readFloat(refdef, 16));
        // The sky behind everything, unless it can be drawn only where its
        // surfaces are seen (drawLayers).
        if (!_r.hasStencil())
            world->drawSky(time);
        // A mirror or portal in view: what's seen through it first, inside
        // its shape; then the rest over it, past its depth.
        if (_r.hasStencil())
            drawPortalView(*world, areaMask, readVec(refdef, 48), 2 * std::atan(ty), tx / ty, viewProj, time);
    }
    drawLayers(time, world && withWorld ? world : nullptr, false);
}

void SceneDrawer::drawLayers(float time, WorldRenderer *world, bool throughPortal) {
    _effectWorld = world;
    // The level's solid surfaces and models, with the dynamic lights over
    // them, and the effects that sort with them (marks); then everything
    // else as the original sorts it: by the shaders' sorts, whether the
    // level's, the models' or the effects', so glass, beams and sprites
    // overlap in the same order as there. Through a mirror or portal, the
    // player's own body (third person) is seen and their weapon (first
    // person) isn't, as the original draws them.
    constexpr float kLastOpaque = 5;
    auto shown = [&](const Placed &p) { return throughPortal ? !p.firstPerson : !p.thirdPerson; };
    for (Effect &fx : _effects) {
        fx.material = fx.beam ? beamMaterial() : material(_effectMaterials, fx.shader, Lighting::kEffect);
        if (fx.material >= 0 && _shaders.get(fx.material).skip)
            fx.material = -1;
        fx.sort = fx.material >= 0 ? _shaders.get(fx.material).sort : 0;
    }
    auto drawModels = [&](float sortMin, float sortMax) {
        for (const Placed &p : _placed) {
            // The player's own body in first person still casts its
            // projected shadow: the original checks it for mode 2 alone
            // (jk2sp.exe 0x474768, jk2mp.exe 0x477ebf).
            const bool body = !throughPortal && p.thirdPerson && p.castsShadow;
            if (!shown(p) && !body)
                continue;
            _r.setDepthRange(p.depthHack && !throughPortal ? refent::kDepthHackRange : 1);
            _models.draw(p.model, p.frame, p.transform, p.light, time - p.shaderTime, p.skin, sortMin, sortMax,
                         p.shader, &p.color, p.oldFrame, p.backLerp, p.pose.get(), fogFor(p),
                         p.castsShadow ? &p.shadowTransform : nullptr, shown(p), p.animFrame);
        }
        _r.setDepthRange(1);
    };
    if (world) {
        world->drawSurfaces(time, 0, kLastOpaque, true);
        for (const Brush &b : _brushes)
            world->drawModel(b.model, b.transform, time, 0, kLastOpaque, b.animFrame);
        world->drawDynamicLights(_lights);
    }
    drawModels(0, kLastOpaque);
    drawEffects(time, 0, kLastOpaque);
    if (world && !throughPortal && _r.hasStencil()) {
        // The sky, as the original draws it: only where the level's sky
        // surfaces are seen past what's solid (marked), so a crack in the
        // level shows nothing behind it rather than the sky.
        gfx::DrawState mark;
        mark.src = gfx::Blend::kZero;
        mark.dst = gfx::Blend::kOne; // colours kept
        mark.depthWrite = false;
        mark.cull = gfx::Cull::kNone;
        _r.setStencilMode(gfx::Renderer3D::StencilMode::kSkyMark);
        world->drawSkyShape(mark);
        _r.setStencilMode(gfx::Renderer3D::StencilMode::kSkyInside);
        world->drawSky(time);
        _r.setStencilMode(gfx::Renderer3D::StencilMode::kNone);
    }

    // Shadow mode 2's volumes, at their own sort, and what they count
    // darkened after everything else (0x45c9f3), in mirrors and portals
    // too: by the models shown, so the player's own body casts none in
    // first person but does where a mirror shows it, as the original
    // leaves out only its "personal" model, which a portal's view has
    // none of (0x474768).
    auto castsHere = [&](const Placed &p) { return p.castsVolume && shown(p); };
    const bool volumes = _r.hasStencil() && std::any_of(_placed.begin(), _placed.end(), castsHere);
    // The translucent sorts this view has.
    std::vector<float> sorts;
    if (world)
        sorts = world->sorts();
    if (volumes)
        sorts.push_back(volumeSort);
    for (const Placed &p : _placed)
        if (shown(p))
            _models.addSorts(p.model, p.skin, p.shader, sorts);
    for (const Effect &fx : _effects)
        if (fx.material >= 0)
            sorts.push_back(fx.sort);
    std::sort(sorts.begin(), sorts.end());
    sorts.erase(std::unique(sorts.begin(), sorts.end()), sorts.end());
    for (float sort : sorts) {
        if (sort <= kLastOpaque)
            continue;
        if (world) {
            world->drawSurfaces(time, sort, sort, true);
            for (const Brush &b : _brushes)
                world->drawModel(b.model, b.transform, time, sort, sort, b.animFrame);
        }
        drawModels(sort, sort);
        drawEffects(time, sort, sort);
        if (volumes && sort == volumeSort)
            drawShadowVolumes(castsHere, throughPortal);
    }
    if (volumes)
        darkenShadowed(throughPortal);
    if (_effectMesh) {
        _r.destroyMesh(_effectMesh);
        _effectMesh = 0;
    }
    _r.setDepthRange(1);
    if (world && !throughPortal && !worldEffectsLast)
        drawWorldEffects(time);
}

void SceneDrawer::drawWorldEffects(float time) {
    for (const WorldEffectBatch &b : _worldEffects) {
        if (b.material < 0 || b.vertices.empty())
            continue;
        std::vector<uint32_t> indices(b.vertices.size());
        for (size_t i = 0; i < indices.size(); ++i)
            indices[i] = uint32_t(i);
        gfx::MeshId mesh = 0;
        if (_r.createMesh(b.vertices, indices, mesh) || !mesh)
            continue;
        if (b.ownView)
            _r.setView(b.viewProj, {0, 0, 0});
        gfx::DrawCall call;
        call.mesh = mesh;
        call.indexCount = uint32_t(indices.size());
        _shaders.draw(b.material, call, 0, time);
        _r.destroyMesh(mesh);
        if (b.ownView)
            _r.setView(_viewProj, _eye);
    }
    _worldEffects.clear();
}

void SceneDrawer::drawWorldEffectsOver(float time) {
    if (_worldEffects.empty())
        return;
    // The last view's projection and place on the screen, over what has
    // been drawn since; its depths are still there.
    _r.setDepthRange(1);
    _r.setView(_viewProj, _eye);
    _r.setViewport(_viewport[0], _viewport[1], _viewport[2], _viewport[3]);
    drawWorldEffects(time);
}

const ShaderCache::Fog *SceneDrawer::fogFor(const Placed &p) const {
    return _effectWorld ? _effectWorld->fogFor(p.fogCenter, p.fogRadius) : nullptr;
}

void SceneDrawer::drawShadowVolumes(const std::function<bool(const Placed &)> &casts, bool throughPortal) {
    std::vector<gfx::Vec3> sides;
    for (const Placed &p : _placed)
        if (casts(p) && !fogFor(p))
            _models.shadowVolume(p.model, p.frame, p.oldFrame, p.backLerp, p.pose.get(), p.skin, p.shader, p.toEntity,
                                 p.entityToWorld, p.entityLight, sides);
    // Counted from 0, as the original clears the stencil for each view
    // (0x45c5cc), across the whole view whatever a mirror's mark leaves
    // out (the darkening keeps to it), nothing drawn but the count: up by
    // the sides facing the eye, then down by those facing away, where
    // they're in front of what's drawn (0x480696 on).
    gfx::DrawState count;
    count.src = gfx::Blend::kZero;
    count.dst = gfx::Blend::kOne;
    count.depthWrite = false;
    count.depthTest = false;
    count.cull = gfx::Cull::kNone;
    _r.setStencilMode(gfx::Renderer3D::StencilMode::kVolumeClear);
    drawViewQuad(count, {1, 1, 1, 1});
    gfx::MeshId mesh = 0;
    if (!sides.empty()) {
        std::vector<gfx::Vertex> vertices(sides.size());
        std::vector<uint32_t> indices(sides.size());
        for (size_t i = 0; i < sides.size(); ++i) {
            for (size_t k = 0; k < 3; ++k)
                vertices[i].pos[k] = sides[i][k];
            indices[i] = uint32_t(i);
        }
        if (_r.createMesh(vertices, indices, mesh))
            mesh = 0;
    }
    if (mesh) {
        gfx::DrawCall call;
        call.mesh = mesh;
        call.indexCount = uint32_t(sides.size());
        call.state = count;
        call.state.depthTest = true;
        call.state.cull = gfx::Cull::kBack;
        _r.setStencilMode(gfx::Renderer3D::StencilMode::kVolumeIncrement);
        _r.draw(call);
        call.state.cull = gfx::Cull::kFront;
        _r.setStencilMode(gfx::Renderer3D::StencilMode::kVolumeDecrement);
        _r.draw(call);
        _r.destroyMesh(mesh);
    }
    // Back to the view's own: inside a mirror's mark through it.
    _r.setStencilMode(throughPortal ? gfx::Renderer3D::StencilMode::kInside : gfx::Renderer3D::StencilMode::kNone);
}

void SceneDrawer::darkenShadowed(bool throughPortal) {
    // Wherever the count isn't 0, the colour times 0.6 (0x480750); in a
    // mirror's or portal's view, only inside its mark.
    gfx::DrawState darken;
    darken.src = gfx::Blend::kDstColor;
    darken.dst = gfx::Blend::kZero;
    darken.depthWrite = false;
    darken.depthTest = false;
    darken.cull = gfx::Cull::kNone;
    _r.setStencilMode(throughPortal ? gfx::Renderer3D::StencilMode::kVolumeShadowedInside
                                    : gfx::Renderer3D::StencilMode::kVolumeShadowed);
    drawViewQuad(darken, {kShadowed, kShadowed, kShadowed, 1});
    // Back to the view's own: inside a mirror's mark through it.
    _r.setStencilMode(throughPortal ? gfx::Renderer3D::StencilMode::kInside : gfx::Renderer3D::StencilMode::kNone);
}

void SceneDrawer::drawViewQuad(const gfx::DrawState &state, const std::array<float, 4> &color) {
    // In clip space: the view's corners.
    std::vector<gfx::Vertex> vertices(4);
    static const float kCorners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (size_t i = 0; i < 4; ++i) {
        vertices[i].pos[0] = kCorners[i][0];
        vertices[i].pos[1] = kCorners[i][1];
    }
    const std::vector<uint32_t> indices{0, 1, 2, 0, 2, 3};
    gfx::MeshId mesh = 0;
    if (_r.createMesh(vertices, indices, mesh) || !mesh)
        return;
    _r.setView(gfx::identity(), _eye);
    gfx::DrawCall call;
    call.mesh = mesh;
    call.indexCount = uint32_t(indices.size());
    call.color = color;
    call.state = state;
    _r.draw(call);
    _r.setView(_layersView.first, _layersView.second);
    _r.destroyMesh(mesh);
}

void SceneDrawer::setWorldEffects(std::vector<WorldEffectBatch> batches) {
    _worldEffects = std::move(batches);
}

namespace {

using V3 = gfx::Vec3;
V3 sub3(const V3 &a, const V3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
float dot3(const V3 &a, const V3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
V3 cross3(const V3 &a, const V3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
V3 scale3(const V3 &a, float s) {
    return {a[0] * s, a[1] * s, a[2] * s};
}
V3 add3(const V3 &a, const V3 &b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

// `v` turned `degrees` about the unit axis `axis`.
V3 rotateAbout(const V3 &v, const V3 &axis, float degrees) {
    const float r = degrees * kPi / 180;
    const float c = std::cos(r);
    const float s = std::sin(r);
    return add3(add3(scale3(v, c), scale3(cross3(axis, v), s)), scale3(axis, dot3(axis, v) * (1 - c)));
}

// Two axes square to the unit `forward`, a right and the up across both:
// Quake III's MakeNormalVectors (jk2sp.exe 0x41e3a0).
std::pair<V3, V3> squareTo(const V3 &forward) {
    V3 right = sub3(V3{forward[2], -forward[0], forward[1]},
                    scale3(forward, forward[2] * forward[0] - forward[0] * forward[1] + forward[1] * forward[2]));
    if (const float len = std::sqrt(dot3(right, right)); len > 0)
        right = scale3(right, 1 / len);
    return {right, cross3(right, forward)};
}

// A 4x4 matrix's inverse (column-major), by Gauss-Jordan elimination.
gfx::Mat4 inverse(const gfx::Mat4 &m) {
    double a[4][8] = {};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c)
            a[r][c] = m[size_t(c * 4 + r)];
        a[r][4 + r] = 1;
    }
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[pivot][c]))
                pivot = r;
        std::swap(a[c], a[pivot]);
        const double p = a[c][c] != 0 ? a[c][c] : 1e-12;
        for (double &v : a[c])
            v /= p;
        for (int r = 0; r < 4; ++r)
            if (r != c) {
                const double f = a[r][c];
                for (int k = 0; k < 8; ++k)
                    a[r][k] -= f * a[c][k];
            }
    }
    gfx::Mat4 out{};
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            out[size_t(c * 4 + r)] = float(a[r][4 + c]);
    return out;
}

} // namespace

void SceneDrawer::drawPortalView(WorldRenderer &world, const std::array<uint8_t, 32> &areaMask, const gfx::Vec3 &left,
                                 float fovY, float aspect, const gfx::Mat4 &mainViewProj, float time) {
    // As the original: the nearest mirror or portal surface in view with a
    // portal entity within 64 units of its plane; a portal (not a mirror)
    // only within its shader's range.
    const auto portals = world.visiblePortals(_eye);
    const PortalEntity *entity = nullptr;
    WorldRenderer::Portal surface;
    for (const auto &p : portals) {
        for (const PortalEntity &e : _portalEntities) {
            const float d = dot3(e.origin, p.normal) - p.dist;
            if (d > 64 || d < -64)
                continue;
            const bool mirror = e.origin == e.oldOrigin;
            float d2 = 0;
            for (size_t k = 0; k < 3; ++k) {
                const float c = std::clamp(_eye[k], p.mins[k], p.maxs[k]) - _eye[k];
                d2 += c * c;
            }
            if (!mirror && d2 > p.range * p.range)
                continue;
            entity = &e;
            surface = p;
            break;
        }
        if (entity)
            break;
    }
    if (!entity)
        return;
    // The surface's axes (its normal, facing the eye, first) and where the
    // view comes out: a mirror's own, turned back; a portal's camera.
    std::array<V3, 3> sAxis;
    sAxis[0] = surface.normal;
    {
        // Any direction across the normal.
        const V3 helper = std::fabs(sAxis[0][2]) < 0.9f ? V3{0, 0, 1} : V3{1, 0, 0};
        sAxis[1] = cross3(helper, sAxis[0]);
        const float l = std::sqrt(dot3(sAxis[1], sAxis[1]));
        sAxis[1] = scale3(sAxis[1], 1 / l);
        sAxis[2] = cross3(sAxis[0], sAxis[1]);
    }
    V3 sOrigin;
    std::array<V3, 3> cAxis;
    V3 cOrigin;
    if (entity->origin == entity->oldOrigin) {
        sOrigin = scale3(sAxis[0], surface.dist);
        cOrigin = sOrigin;
        cAxis = {scale3(sAxis[0], -1), sAxis[1], sAxis[2]};
    } else {
        const float d = dot3(entity->origin, sAxis[0]) - surface.dist;
        sOrigin = sub3(entity->origin, scale3(sAxis[0], d));
        cOrigin = entity->oldOrigin;
        cAxis = {scale3(entity->axes[0], -1), scale3(entity->axes[1], -1), entity->axes[2]};
        // Turning, as its frames and skin number say.
        float turn = 0;
        if (entity->oldFrame)
            turn = entity->frame ? time * float(entity->frame)
                                 : float(entity->skinNum) + std::sin(time * 1000 * 0.003f) * 4;
        else
            turn = float(entity->skinNum);
        if (turn != 0) {
            cAxis[1] = rotateAbout(cAxis[1], cAxis[0], turn);
            cAxis[2] = cross3(cAxis[0], cAxis[1]);
        }
    }
    auto mirrorVector = [&](const V3 &v) {
        V3 out{};
        for (size_t i = 0; i < 3; ++i)
            out = add3(out, scale3(cAxis[i], dot3(v, sAxis[i])));
        return out;
    };
    auto mirrorPoint = [&](const V3 &p) { return add3(mirrorVector(sub3(p, sOrigin)), cOrigin); };
    // The main view's placement taken through it.
    const V3 forward = readVec(_mainRefdef, 36);
    const V3 up = readVec(_mainRefdef, 60);
    const V3 eye = mirrorPoint(_eye);
    const V3 f2 = mirrorVector(forward);
    const V3 l2 = mirrorVector(left);
    const V3 u2 = mirrorVector(up);
    const bool mirrored = dot3(cross3(f2, l2), u2) < 0; // turned inside out: drawn flipped
    const gfx::Mat4 view = gfx::lookAlong(eye, f2, u2);
    gfx::Mat4 proj = gfx::perspective(fovY, aspect, 4, 32768);
    if (mirrored)
        for (int c = 0; c < 4; ++c)
            proj[size_t(c * 4)] = -proj[size_t(c * 4)];
    // Nothing between the camera and the surface: the near plane laid on
    // the surface's plane (as seen from the camera, facing away from it),
    // so what's behind it is clipped (Lengyel's oblique near plane, for
    // depth 0 to 1).
    {
        const V3 n = scale3(cAxis[0], -1);
        const float d = dot3(cOrigin, n);
        const gfx::Mat4 viewInverse = inverse(view);
        // The plane in the view's own space: (view^-1)^T times (n, -d).
        std::array<float, 4> plane{};
        const std::array<float, 4> world{n[0], n[1], n[2], -d};
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 4; ++i)
                plane[size_t(j)] += viewInverse[size_t(j * 4 + i)] * world[size_t(i)];
        const gfx::Mat4 projInverse = inverse(proj);
        const std::array<float, 4> corner{plane[0] > 0 ? 1.0f : -1.0f, plane[1] > 0 ? 1.0f : -1.0f, 1, 1};
        std::array<float, 4> q{};
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                q[size_t(r)] += projInverse[size_t(c * 4 + r)] * corner[size_t(c)];
        const float s = plane[0] * q[0] + plane[1] * q[1] + plane[2] * q[2] + plane[3] * q[3];
        if (std::fabs(s) > 1e-9f)
            for (int c = 0; c < 4; ++c)
                proj[size_t(c * 4 + 2)] = plane[size_t(c)] / s;
    }
    const gfx::Mat4 viewProj = gfx::multiply(proj, view);

    // Where the surface is on the screen, marked; the view through it
    // drawn only there (its own sky first), turned inside out for a mirror.
    gfx::DrawState shape;
    shape.src = gfx::Blend::kZero;
    shape.dst = gfx::Blend::kOne; // colours kept
    shape.depthTest = shape.depthWrite = false;
    shape.cull = gfx::Cull::kNone;
    _r.setStencilMode(gfx::Renderer3D::StencilMode::kMark);
    world.drawSurfaceShape(surface.surface, shape);
    _r.setStencilMode(gfx::Renderer3D::StencilMode::kInside);
    _r.setMirrored(mirrored);
    _r.setView(viewProj, eye);
    world.setView(1, entity->oldOrigin, areaMask, viewProj);
    world.setCamera(l2, u2, f2, mirrored);
    _models.setCamera(l2, u2, f2, mirrored);
    world.drawSky(time);
    _layersView = {viewProj, eye};
    drawLayers(time, &world, true);
    _layersView = {mainViewProj, _eye};
    // Back to the main view: the surface's depth written, so nothing
    // behind it draws over what's seen through it.
    _r.setMirrored(false);
    _r.setStencilMode(gfx::Renderer3D::StencilMode::kNone);
    _r.clearDepth();
    _r.setView(mainViewProj, _eye);
    world.setView(0, _eye, areaMask, mainViewProj);
    world.setCamera(left, up, forward, false);
    _models.setCamera(left, up, forward, false);
    gfx::DrawState depth = shape;
    depth.depthTest = depth.depthWrite = true;
    world.drawSurfaceShape(surface.surface, depth);
    ++_portalViews;
}

std::array<float, 4> SceneDrawer::entityColor(const std::vector<uint8_t> &e) const {
    // refEntity_t's colour: bytes r, g, b, a.
    std::array<float, 4> c{};
    for (size_t i = 0; i < 4; ++i)
        c[i] = (_layout.rgba + i < e.size() ? e[_layout.rgba + i] : 255) / 255.0f;
    return c;
}

float SceneDrawer::shaderTime(const std::vector<uint8_t> &e, float time) const {
    // When the entity's shader animations start, in seconds (Quake III's
    // shaderTime): an explosion's from its first frame. Only a time that
    // has come is taken.
    const float t = readFloat(e, _layout.shaderTime);
    return t > 0 && t <= time + 1 ? t : 0;
}

int SceneDrawer::animFrame(const std::vector<uint8_t> &e) const {
    if (!_layout.setAnimIndex || !(readInt(e, _layout.flags) & _layout.setAnimIndex))
        return -1;
    // A frame below 0 isn't one the original can pick: taken as 0.
    return std::max(0, readInt(e, _layout.skinNum));
}

void SceneDrawer::addRavenBolt(const std::vector<uint8_t> &e, const gfx::Vec3 &origin) {
    // Raven's shape (raven::electricityStrips), each strip a quad lying
    // across the plane through the eye and both ends.
    gfx::Vec3 end = readVec(e, _layout.oldOrigin);
    const int32_t flags = readInt(e, _layout.flags);
    // Growing, it reaches its end over its life (jk2sp.exe 0x485a74).
    if ((flags & refent::kGrow) && _layout.boltEndTime && _layout.boltLife) {
        const float life = readFloat(e, _layout.boltLife);
        const float left = life != 0 ? (readFloat(e, _layout.boltEndTime) - float(_viewTime)) / life : 0;
        const float reach = std::clamp(1 - left, 0.0f, 1.0f);
        for (size_t k = 0; k < 3; ++k)
            end[k] = origin[k] + (end[k] - origin[k]) * reach;
    }
    auto random = [this] { return (float(nextRandom() & 0x7fff) / 32767.0f - 0.5f) * 2; };
    const float width = readFloat(e, _layout.width);
    const float chaos = readFloat(e, _layout.jitter);
    const int32_t seed = readInt(e, _layout.frame);
    const bool tapered = (flags & refent::kTapered) != 0;
    const std::vector<raven::BoltStrip> strips =
        singlePlayerBolts
            ? raven::spElectricityStrips(
                  {origin, end, width, chaos, seed, tapered, (flags & refent::kForked) != 0, boltDepth}, random)
            : raven::electricityStrips(origin, end, width, chaos, seed, tapered, random);
    gfx::Vec3 v1{};
    gfx::Vec3 v2{};
    for (size_t k = 0; k < 3; ++k) {
        v1[k] = origin[k] - _eye[k];
        v2[k] = end[k] - _eye[k];
    }
    gfx::Vec3 right{v1[1] * v2[2] - v1[2] * v2[1], v1[2] * v2[0] - v1[0] * v2[2], v1[0] * v2[1] - v1[1] * v2[0]};
    if (const float len = std::sqrt(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]); len > 1e-6f)
        for (float &c : right)
            c /= len;
    const int32_t rgba = readInt(e, _layout.rgba);
    auto vertex = [&](const gfx::Vec3 &at, float width, float s, float t) {
        gfx::Vertex v{};
        for (size_t k = 0; k < 3; ++k)
            v.pos[k] = at[k] + right[k] * width;
        v.uv[0] = s;
        v.uv[1] = t;
        v.normal[2] = 1;
        std::memcpy(v.color, &rgba, 4);
        _effectVertices.push_back(v);
        return uint32_t(_effectVertices.size() - 1);
    };
    // The texture across each strip and along it as far as the strip says.
    for (const raven::BoltStrip &st : strips) {
        const uint32_t a = vertex(st.from, st.fromWidth, 0, st.fromT);
        const uint32_t b = vertex(st.from, -st.fromWidth, 1, st.fromT);
        const uint32_t c = vertex(st.to, st.toWidth, 0, st.toT);
        const uint32_t d = vertex(st.to, -st.toWidth, 1, st.toT);
        for (uint32_t i : {a, b, c, c, b, d})
            _effectIndices.push_back(i);
    }
}

uint32_t SceneDrawer::effectVertex(const gfx::Vec3 &pos, float s, float t, const std::array<uint8_t, 4> &rgba) {
    gfx::Vertex v{};
    for (size_t k = 0; k < 3; ++k)
        v.pos[k] = pos[k];
    v.uv[0] = s;
    v.uv[1] = t;
    v.normal[2] = 1;
    std::memcpy(v.color, rgba.data(), 4);
    _effectVertices.push_back(v);
    return uint32_t(_effectVertices.size() - 1);
}

void SceneDrawer::addCylinder(const std::vector<uint8_t> &e, const gfx::Vec3 &origin) {
    // A ring or cone round the first axis: the first width at its base
    // (the game's other point, or the origin), the second at its top (the
    // origin, or a height up the axis), round from the axis' square
    // (jk2sp.exe 0x484ef0, jk2mp.exe 0x4933b0).
    std::array<uint8_t, 4> rgba{};
    std::memcpy(rgba.data(), &e[_layout.rgba], 4);
    V3 axis = readVec(e, _layout.axes);
    if (const float len = std::sqrt(dot3(axis, axis)); len > 0)
        axis = scale3(axis, 1 / len);
    const V3 side = squareTo(axis).first;
    const float r0 = readFloat(e, _layout.width);
    const float r1 = readFloat(e, _layout.endWidth);
    const float around = _layout.cylinderRepeat && readFloat(e, _layout.cylinderRepeat) > 0
                             ? readFloat(e, _layout.cylinderRepeat)
                             : 1.0f;
    const V3 base = _layout.cylinderBase ? readVec(e, _layout.cylinderBase) : origin;
    const V3 top = _layout.cylinderBase ? origin : add3(origin, scale3(axis, readFloat(e, _layout.repeat)));
    int sides = 24;
    if (_layout.cylinderSides) {
        // Fewer sides the further off its middle is, and the wider the view.
        const V3 off = sub3(scale3(add3(base, top), 0.5f), _eye);
        const float distance = std::sqrt(dot3(off, off));
        sides = std::clamp(int((1 - _fovX / 90 * distance / _layout.cylinderFar) * float(_layout.cylinderSides)), 8,
                           int(_layout.cylinderSides));
    }
    auto ring = [&](const V3 &at, float r, int i) {
        return add3(at, scale3(rotateAbout(side, axis, 360.0f * float(i) / float(sides)), r));
    };
    auto tri = [&](uint32_t a, uint32_t b, uint32_t c) {
        for (uint32_t k : {a, b, c})
            _effectIndices.push_back(k);
    };
    if (_layout.cylinderCones && (r0 < 0.3f) != (r1 < 0.3f)) {
        // A cone: the wider end a ring (t 1), the other its point (t 0,
        // between each side's two s) (0x4854b0).
        const bool baseWide = r0 >= r1;
        const V3 &wide = baseWide ? base : top;
        const V3 &point = baseWide ? top : base;
        const float r = baseWide ? r0 : r1;
        for (int i = 0; i < sides; ++i) {
            const uint32_t a = effectVertex(ring(wide, r, i), float(i) / float(sides), 1, rgba);
            const uint32_t b = effectVertex(point, (float(i) + 0.5f) / float(sides), 0, rgba);
            const uint32_t c = effectVertex(ring(wide, r, i + 1), float(i + 1) / float(sides), 1, rgba);
            tri(a, b, c);
        }
        return;
    }
    // Raven's texture runs up from its base; Elite Force's taken as down.
    const float baseT = _layout.cylinderSides ? 0.0f : 1.0f;
    uint32_t prevA = 0;
    uint32_t prevB = 0;
    for (int i = 0; i <= sides; ++i) {
        const float s = around * float(i) / float(sides);
        const uint32_t a = effectVertex(ring(base, r0, i), s, baseT, rgba);
        const uint32_t b = effectVertex(ring(top, r1, i), s, 1 - baseT, rgba);
        if (i) {
            tri(prevA, a, b);
            tri(prevA, b, prevB);
        }
        prevA = a;
        prevB = b;
    }
}

void SceneDrawer::addLathe(const std::vector<uint8_t> &e, const gfx::Vec3 &origin) {
    // A cubic Bezier profile in (out, up) from its axes' first two words
    // (the first three control points) and its old origin's (the last),
    // turned round the vertical at the origin; its texture round it in s,
    // up the profile in t (jk2sp.exe 0x486a20; the GPL source's
    // RB_SurfaceLathe as a guide). Galak's shield (gfx/effects/irid_shield).
    std::array<uint8_t, 4> rgba{};
    std::memcpy(rgba.data(), &e[_layout.rgba], 4);
    // While it builds (its end time, a float at 136 in ms, to come) only
    // part of the profile; for a second after the time in its frame (hit),
    // the texture's t wavers.
    float reach = 1;
    const float endTime = readFloat(e, _layout.rotation);
    if (endTime != 0 && endTime > float(_viewTime))
        reach = 1 - (endTime - float(_viewTime)) * 0.001f;
    float pain = 0;
    const int32_t hit = readInt(e, _layout.frame);
    if (hit != 0 && hit + 1000 > _viewTime)
        pain = (1 - float(_viewTime - hit) * 0.001f) * 0.08f;
    // Coarser by r_lodbias (at 0: 20 rings of 36 sides), above 3 taken as
    // 3; below 0 the original's loop never ends.
    const int lod = std::clamp(lodBias + 1, 1, 4);
    const float step = 0.05f * float(lod);
    const int turn = 10 * lod;
    std::array<std::array<float, 2>, 4> p{};
    for (size_t i = 0; i < 2; ++i) {
        p[0][i] = readFloat(e, _layout.axes + 4 * i);
        p[1][i] = readFloat(e, _layout.axes + 12 + 4 * i);
        p[2][i] = readFloat(e, _layout.axes + 24 + 4 * i);
        p[3][i] = readFloat(e, _layout.oldOrigin + 4 * i);
    }
    const float seconds = float(_viewTime) * 0.001f;
    auto vertex = [&](const std::array<float, 2> &profile, int degrees, float t) {
        const float x = profile[0] * std::cos(float(degrees) * kPi / 180);
        const float y = profile[0] * std::sin(float(degrees) * kPi / 180);
        const auto wave = float(int((x + y) * 0.1f));
        return effectVertex(add3(origin, V3{x, y, profile[1]}), float(degrees) / 360.0f,
                            t + std::cos(wave + seconds) * pain, rgba);
    };
    std::array<float, 2> last = p[0];
    for (float mu = 0; mu <= 1.01f * reach; mu += step) {
        const float m = 1 - mu;
        std::array<float, 2> now{};
        for (size_t i = 0; i < 2; ++i)
            now[i] =
                m * m * m * p[0][i] + 3 * mu * m * m * p[1][i] + 3 * mu * mu * m * p[2][i] + mu * mu * mu * p[3][i];
        for (int t = turn; t <= 360; t += turn) {
            const uint32_t a = vertex(last, t - turn, mu - step);
            const uint32_t b = vertex(now, t - turn, mu);
            const uint32_t c = vertex(last, t, mu - step);
            const uint32_t d = vertex(now, t, mu);
            for (uint32_t k : {a, b, d, d, c, a})
                _effectIndices.push_back(k);
        }
        last = now;
    }
}

void SceneDrawer::addClouds(const std::vector<uint8_t> &e, const gfx::Vec3 &origin) {
    // A layer of cloud turned round the vertical at the origin in 30
    // degree steps, from the rotation out to the radius: a disk, or with
    // the grow flag a tube; bowed up or down by the back lerp times the
    // radius, greyer towards its edges by the colour's red (jk2sp.exe
    // 0x487300; the GPL source's RB_SurfaceClouds as a guide).
    // bespin_undercity's fx_cloudlayer.
    struct Profile {
        std::vector<float> strip;
        std::vector<float> shade;
        std::vector<float> bow;
    };
    static const Profile kDisk{{0, 0.4f, 0.7f, 1}, {1, 1, 0.4f, 0}, {0, 0, 0.008f, 0.02f}};
    static const Profile kTube{
        {0, 0.05f, 0.1f, 0.5f, 0.7f, 1}, {0, 0.45f, 1, 1, 0.45f, 0}, {0, 0.004f, 0.006f, 0.01f, 0.006f, 0}};
    const bool tube = (readInt(e, _layout.flags) & refent::kGrow) != 0;
    const Profile &pr = tube ? kTube : kDisk;
    const float outer = readFloat(e, _layout.radius);
    const float inner = readFloat(e, _layout.rotation);
    // The tube bows the other way (the original turns the entity's own
    // back lerp round each time it's drawn).
    const float bend = readFloat(e, _layout.backLerp) * (tube ? -1.0f : 1.0f);
    uint8_t red = 0;
    uint8_t alpha = 0;
    std::memcpy(&red, &e[_layout.rgba], 1);
    std::memcpy(&alpha, &e[_layout.rgba + 3], 1);
    auto vertex = [&](size_t i, int degrees) {
        const float out = pr.strip[i] * (outer - inner) + inner;
        const V3 at = add3(origin, V3{out * std::cos(float(degrees) * kPi / 180),
                                      out * std::sin(float(degrees) * kPi / 180), pr.bow[i] * outer * bend});
        const auto grey = uint8_t(float(red) * pr.shade[i]);
        return effectVertex(at, at[0] * 0.1f, at[1] * 0.1f, {grey, grey, grey, alpha});
    };
    for (size_t i = 0; i + 1 < pr.strip.size(); ++i)
        for (int t = 30; t <= 360; t += 30) {
            const uint32_t a = vertex(i, t - 30);
            const uint32_t b = vertex(i + 1, t - 30);
            const uint32_t c = vertex(i, t);
            const uint32_t d = vertex(i + 1, t);
            for (uint32_t k : {a, b, d, d, c, a})
                _effectIndices.push_back(k);
        }
}

void SceneDrawer::addEffect(const std::vector<uint8_t> &e, const gfx::Vec3 &left, const gfx::Vec3 &up, float time) {
    const int32_t type = readInt(e, _layout.type);
    const int32_t shader = readInt(e, _layout.customShader);
    const bool beam = type == _layout.typeBeam;
    if (shader <= 0 && !beam)
        return;
    using V = gfx::Vec3;
    auto add = [](const V &a, const V &b, float s) { return V{a[0] + b[0] * s, a[1] + b[1] * s, a[2] + b[2] * s}; };
    auto sub = [](const V &a, const V &b) { return V{a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
    auto cross = [](const V &a, const V &b) {
        return V{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    };
    auto normalized = [](V v) {
        const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (len > 1e-6f)
            for (float &c : v)
                c /= len;
        return v;
    };
    const auto first = uint32_t(_effectIndices.size());
    const int32_t rgba = readInt(e, _layout.rgba);
    auto vertex = [&](const V &pos, float s, float t) {
        gfx::Vertex v{};
        for (size_t k = 0; k < 3; ++k)
            v.pos[k] = pos[k];
        v.uv[0] = s;
        v.uv[1] = t;
        v.normal[2] = 1;
        std::memcpy(v.color, &rgba, 4); // bytes r, g, b, a
        _effectVertices.push_back(v);
        return uint32_t(_effectVertices.size() - 1);
    };
    auto quad = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
        for (uint32_t i : {a, b, c, a, c, d})
            _effectIndices.push_back(i);
    };
    // A ribbon through `points`, facing the eye (or lying across
    // `across`), as wide as `widths` says at each; the texture across it
    // in s and along it in t, to `repeat` at the end.
    auto ribbon = [&](const std::vector<V> &points, const std::vector<float> &widths, float repeat,
                      const V *across = nullptr) {
        uint32_t prevA = 0;
        uint32_t prevB = 0;
        for (size_t i = 0; i < points.size(); ++i) {
            const V along = sub(points[std::min(i + 1, points.size() - 1)], points[i ? i - 1 : 0]);
            const V side = across ? *across : normalized(cross(along, sub(_eye, points[i])));
            const float t = repeat * float(i) / float(points.size() - 1);
            const uint32_t a = vertex(add(points[i], side, widths[i] / 2), 0, t);
            const uint32_t b = vertex(add(points[i], side, -widths[i] / 2), 1, t);
            if (i)
                quad(prevA, a, b, prevB);
            prevA = a;
            prevB = b;
        }
    };
    const V origin = readVec(e, _layout.origin);
    if (type == _layout.typeSprite || type == _layout.typeQuad) {
        const float r = readFloat(e, _layout.radius);
        V l = left;
        V u = up;
        if (type == _layout.typeQuad && _layout.quadFacesAxis) {
            // Square to the way it faces, then turned.
            const auto [right, upward] = squareTo(normalized(readVec(e, _layout.axes)));
            const float deg = readFloat(e, _layout.rotation);
            const float c = std::cos(deg * kPi / 180);
            const float sn = std::sin(deg * kPi / 180);
            for (size_t i = 0; i < 3; ++i) {
                l[i] = right[i] * c - upward[i] * sn;
                u[i] = upward[i] * c + right[i] * sn;
            }
        } else if (type == _layout.typeQuad) {
            l = readVec(e, _layout.axes + 12);
            u = readVec(e, _layout.axes + 24);
        } else if (const float deg = readFloat(e, _layout.rotation); deg != 0) {
            // Quake III's turn (jk2sp.exe 0x484bff, jk2mp.exe 0x49468c).
            const float c = std::cos(deg * kPi / 180);
            const float sn = std::sin(deg * kPi / 180);
            for (size_t i = 0; i < 3; ++i) {
                l[i] = left[i] * c - up[i] * sn;
                u[i] = up[i] * c + left[i] * sn;
            }
        }
        quad(vertex(add(add(origin, l, r), u, r), 0, 0), vertex(add(add(origin, l, -r), u, r), 1, 0),
             vertex(add(add(origin, l, -r), u, -r), 1, 1), vertex(add(add(origin, l, r), u, -r), 0, 1));
    } else if (type == _layout.typeSaberGlow) {
        // Sprites facing the eye back from the blade's tip, each 0.017 wider
        // than the one before and 0.65 of its own width further back, then
        // one at the hilt 5.5 to 5.75 across (jk2mp.exe 0x494903, jk2sp.exe
        // 0x486820).
        auto sprite = [&](const V &at, float r) {
            quad(vertex(add(add(at, left, r), up, r), 0, 0), vertex(add(add(at, left, -r), up, r), 1, 0),
                 vertex(add(add(at, left, -r), up, -r), 1, 1), vertex(add(add(at, left, r), up, -r), 0, 1));
        };
        const V dir = readVec(e, _layout.axes);
        float r = readFloat(e, _layout.radius);
        if (r > 0)
            for (float i = readFloat(e, _layout.saberLength); i > 0;) {
                sprite(add(origin, dir, i), r);
                r += 0.017f;
                i -= r * 0.65f;
            }
        sprite(origin, 5.5f + float(nextRandom() & 0x7fff) / 32767.0f * 0.25f);
    } else if (type == _layout.typeLine || type == _layout.typeOrientedLine || type == _layout.typeTaperedLine) {
        const float breadth = _layout.lineWidthIsHalf ? 2.0f : 1.0f;
        const float w0 = readFloat(e, _layout.width) * breadth;
        const float w1 = type == _layout.typeTaperedLine ? readFloat(e, _layout.endWidth) * breadth : w0;
        const float repeat = _layout.repeat && readFloat(e, _layout.repeat) > 0 ? readFloat(e, _layout.repeat) : 1.0f;
        const V across = normalized(readVec(e, _layout.axes + 12));
        ribbon({origin, readVec(e, _layout.oldOrigin)}, {w0, w1}, repeat,
               type == _layout.typeOrientedLine ? &across : nullptr);
    } else if (beam) {
        // Quake III's: a tube of six sides, radius 4, from the origin to
        // the old origin.
        const V end = readVec(e, _layout.oldOrigin);
        const V dir = normalized(sub(end, origin));
        if (std::fabs(dir[0]) + std::fabs(dir[1]) + std::fabs(dir[2]) < 1e-6f)
            return;
        V perp = normalized(cross(dir, std::fabs(dir[2]) < 0.9f ? V{0, 0, 1} : V{1, 0, 0}));
        const V perp2 = cross(dir, perp);
        constexpr int kSides = 6;
        uint32_t prevA = 0;
        uint32_t prevB = 0;
        for (int i = 0; i <= kSides; ++i) {
            const float ang = 2 * kPi * float(i % kSides) / kSides;
            const V radial =
                add(V{perp[0] * std::cos(ang), perp[1] * std::cos(ang), perp[2] * std::cos(ang)}, perp2, std::sin(ang));
            const uint32_t a = vertex(add(origin, radial, 4), 0, 0);
            const uint32_t b = vertex(add(end, radial, 4), 0, 0);
            if (i)
                quad(prevA, a, b, prevB);
            prevA = a;
            prevB = b;
        }
    } else if (type == _layout.typeCurve) {
        // A cubic Bezier curve from the origin through two control points
        // to the old origin.
        const V p0 = origin;
        const V p1 = readVec(e, _layout.control1);
        const V p2 = readVec(e, _layout.control2);
        const V p3 = readVec(e, _layout.oldOrigin);
        std::vector<V> points;
        constexpr int kSteps = 16;
        for (int i = 0; i <= kSteps; ++i) {
            const float t = float(i) / kSteps;
            const float m = 1 - t;
            V p{};
            for (size_t k = 0; k < 3; ++k)
                p[k] = m * m * m * p0[k] + 3 * m * m * t * p1[k] + 3 * m * t * t * p2[k] + t * t * t * p3[k];
            points.push_back(p);
        }
        ribbon(points, std::vector<float>(points.size(), readFloat(e, _layout.width)), 1);
    } else if (type == _layout.typeBolt && _layout.ravenBolt) {
        addRavenBolt(e, origin);
    } else if (type == _layout.typeBolt) {
        // Electricity: a line broken into steps, each point pushed aside at
        // random by the jitter times the step's length; new each frame.
        const V end = readVec(e, _layout.oldOrigin);
        const V along = sub(end, origin);
        const float len = std::sqrt(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]);
        const V dir = normalized(along);
        V side1 = normalized(cross(dir, V{0, 0, 1}));
        if (std::fabs(dir[2]) > 0.99f)
            side1 = V{1, 0, 0};
        const V side2 = cross(dir, side1);
        const int steps = std::clamp(int(len / 16), 2, 32);
        const float jitter = readFloat(e, _layout.jitter) * len / float(steps);
        std::vector<V> points;
        for (int i = 0; i <= steps; ++i) {
            V p = add(origin, along, float(i) / float(steps));
            if (i > 0 && i < steps) {
                const float r1 = float(nextRandom() % 2001) / 1000.0f - 1;
                const float r2 = float(nextRandom() % 2001) / 1000.0f - 1;
                p = add(add(p, side1, r1 * jitter), side2, r2 * jitter);
            }
            points.push_back(p);
        }
        const float scale = _layout.repeat ? readFloat(e, _layout.repeat) : 0.0f;
        ribbon(points, std::vector<float>(points.size(), readFloat(e, _layout.width)),
               scale > 0 ? len * scale / 16 : 1);
    } else if (type == _layout.typeCylinder) {
        addCylinder(e, origin);
    } else if (type == _layout.typeLathe) {
        addLathe(e, origin);
    } else if (type == _layout.typeClouds) {
        addClouds(e, origin);
    } else {
        ++_otherEntities;
        return;
    }
    Effect fx{shader,
              first,
              uint32_t(_effectIndices.size()) - first,
              entityColor(e),
              shaderTime(e, time),
              (readInt(e, _layout.flags) & refent::kDepthHack) != 0};
    if (beam) {
        fx.beam = true;
        fx.color = {1, 0, 0, 1};
        if (_layout.beamSkinColour && readInt(e, _layout.skinNum) == 1)
            fx.color = {0, 1, 0, 1};
        else if (_layout.beamSkinColour && readInt(e, _layout.skinNum) == 2)
            fx.color = {0.5f, 0.5f, 1, 1};
    }
    // Its fog by the sphere at its origin, its radius whatever the kind
    // (jk2sp.exe 0x472f5f: sprites, quads, beams, lines, electricity...).
    const V o = readVec(e, _layout.origin);
    const float r = readFloat(e, _layout.radius);
    fx.fogged = true;
    fx.fogLow = {o[0] - r, o[1] - r, o[2] - r};
    fx.fogHigh = {o[0] + r, o[1] + r, o[2] + r};
    _effects.push_back(fx);
}

std::string SceneDrawer::effectSummary() const {
    std::map<std::string, int> counts;
    for (const Effect &fx : _effects)
        ++counts[name(_handles.shaders, fx.shader)];
    std::vector<std::pair<int, std::string>> order;
    for (const auto &[n, c] : counts)
        order.emplace_back(-c, n.empty() ? "(none)" : n);
    std::sort(order.begin(), order.end());
    std::string out;
    for (size_t i = 0; i < order.size() && i < 4; ++i)
        out += (i ? ", " : "") + order[i].second + " x" + std::to_string(-order[i].first);
    if (order.size() > 4)
        out += ", ...";
    return out;
}

void SceneDrawer::drawEffects(float time, float sortMin, float sortMax) {
    // This view's effects whose shaders sort in sortMin..sortMax, in the
    // order the program added them.
    if (_effects.empty())
        return;
    if (!_effectMesh && (_r.createMesh(_effectVertices, _effectIndices, _effectMesh) || !_effectMesh))
        return;
    for (const Effect &fx : _effects) {
        if (fx.material < 0 || fx.sort < sortMin || fx.sort > sortMax)
            continue;
        gfx::DrawCall call;
        call.mesh = _effectMesh;
        call.firstIndex = fx.firstIndex;
        call.indexCount = fx.indexCount;
        _r.setDepthRange(fx.depthHack ? refent::kDepthHackRange : 1);
        _shaders.draw(fx.material, call, 0, time - fx.shaderTime, false, &fx.color);
        if (const ShaderCache::Fog *fog =
                _effectWorld && fx.fogged ? _effectWorld->fogForBox(fx.fogLow, fx.fogHigh, fx.polygon) : nullptr)
            _shaders.drawFog(fx.material, call, *fog, time - fx.shaderTime);
    }
    _r.setDepthRange(1);
}

void SceneDrawer::placeEntities(const Scene &scene, const View &view, const LightGrid &grid, float time) {
    // The view's entities: models where the program put them, and effects
    // as quads facing the eye (refdef_t's axes: left at 48, up at 60).
    _placed.clear();
    _portalEntities.clear();
    _brushes.clear();
    _effects.clear();
    _effectVertices.clear();
    _effectIndices.clear();
    _otherEntities = 0;
    _unloadable.clear();
    const gfx::Vec3 left = readVec(view.refdef, 48);
    const gfx::Vec3 up = readVec(view.refdef, 60);
    _viewTime = readInt(view.refdef, 72);
    _fovX = readFloat(view.refdef, 16);
    _forward = readVec(view.refdef, 36);
    _focal = 1 / std::tan(std::clamp(readFloat(view.refdef, 20), 1.0f, 170.0f) * kPi / 360.0f);
    // Polygons (marks: scorches, holes, shadows): each vertex a position,
    // texture coordinates and a colour (Quake III's polyVert_t, 24 bytes),
    // drawn as a fan.
    for (size_t i = view.firstPoly; i < view.firstPoly + view.polyCount && i < scene.polys.size(); ++i) {
        const auto &poly = scene.polys[i];
        const size_t n = std::min(size_t(std::max(poly.vertexCount, 0)), poly.vertices.size() / 24);
        if (n < 3 || poly.shader <= 0)
            continue;
        const auto base = uint32_t(_effectVertices.size());
        const auto first = uint32_t(_effectIndices.size());
        for (size_t k = 0; k < n; ++k) {
            gfx::Vertex v{};
            std::memcpy(v.pos, &poly.vertices[k * 24], 12);
            std::memcpy(v.uv, &poly.vertices[k * 24 + 12], 8);
            std::memcpy(v.color, &poly.vertices[k * 24 + 20], 4);
            v.normal[2] = 1;
            _effectVertices.push_back(v);
        }
        for (uint32_t k = 1; k + 1 < n; ++k)
            for (uint32_t idx : {0u, k, k + 1})
                _effectIndices.push_back(base + idx);
        Effect fx{poly.shader, first, uint32_t(_effectIndices.size()) - first, {1, 1, 1, 1}, 0};
        // Its fog by its points' bounds (jk2sp.exe 0x477a85, stvoyHM.exe
        // 0x46b9e1).
        fx.fogged = true;
        fx.polygon = true;
        for (size_t j = 0; j < 3; ++j)
            fx.fogLow[j] = fx.fogHigh[j] = _effectVertices[base].pos[j];
        for (size_t k = 1; k < n; ++k)
            for (size_t j = 0; j < 3; ++j) {
                fx.fogLow[j] = std::min(fx.fogLow[j], _effectVertices[base + k].pos[j]);
                fx.fogHigh[j] = std::max(fx.fogHigh[j], _effectVertices[base + k].pos[j]);
            }
        _effects.push_back(fx);
    }
    for (size_t i = view.firstEntity; i < view.firstEntity + view.entityCount && i < scene.entities.size(); ++i) {
        const std::vector<uint8_t> &e = scene.entities[i].bytes;
        if (readInt(e, _layout.type) == _layout.typePortal) {
            // A mirror's or portal's camera (Quake III's portal surface,
            // its type one on in Elite Force's numbering): where it is,
            // where it looks from (the same for a mirror), its axes, and
            // how it turns (frame, old frame, skin number).
            _portalEntities.push_back(
                {readVec(e, _layout.origin),
                 readVec(e, _layout.oldOrigin),
                 {readVec(e, _layout.axes), readVec(e, _layout.axes + 12), readVec(e, _layout.axes + 24)},
                 readInt(e, _layout.frame),
                 readInt(e, _layout.oldFrame),
                 readInt(e, _layout.skinNum)});
            continue;
        }
        if (readInt(e, _layout.type) != _layout.typeModel) {
            if (showEffects)
                addEffect(e, left, up, time);
            continue;
        }
        if (!showModels)
            continue;
        const int32_t flags = readInt(e, _layout.flags);
        // One of the level's own models (*1, *2...: doors, lifts), where the
        // game has moved it.
        if (const std::string &n = name(_handles.models, readInt(e, _layout.model)); n.size() > 1 && n[0] == '*') {
            std::array<gfx::Vec3, 3> axes{readVec(e, _layout.axes), readVec(e, _layout.axes + 12),
                                          readVec(e, _layout.axes + 24)};
            if (axes[0] == gfx::Vec3{} && axes[1] == gfx::Vec3{} && axes[2] == gfx::Vec3{})
                axes = {gfx::Vec3{1, 0, 0}, gfx::Vec3{0, 1, 0}, gfx::Vec3{0, 0, 1}}; // left cleared: unturned
            _brushes.push_back({std::atoi(n.c_str() + 1), placement(readVec(e, _layout.origin), axes), animFrame(e)});
            continue;
        }
        // A Ghoul2 instance with models (single player's client game points
        // every entity at its instance, even one with none: then its model
        // is drawn, as the original's renderer does).
        if (_layout.ghoul2 && readInt(e, _layout.ghoul2) && ghoul2Poses &&
            placeGhoul2(e, readInt(view.refdef, 72), grid, time))
            continue;
        const int model = modelId(readInt(e, _layout.model));
        if (model < 0)
            continue;
        Placed p;
        const gfx::Vec3 origin = readVec(e, _layout.origin);
        p.model = _models.lod(model, lodLevel(model, readInt(e, _layout.frame), origin));
        const std::array<gfx::Vec3, 3> axes{readVec(e, _layout.axes), readVec(e, _layout.axes + 12),
                                            readVec(e, _layout.axes + 24)};
        p.transform = placement(origin, axes);
        // The frame's sphere moved by the entity but not turned, as the
        // original's (0x4749db).
        if (const Md3Model &md3 = _models.model(p.model); !md3.frames.empty()) {
            const int frames = int(md3.frames.size());
            const Md3Frame &f = md3.frames[size_t(((readInt(e, _layout.frame) % frames) + frames) % frames)];
            for (size_t k = 0; k < 3; ++k)
                p.fogCenter[k] = origin[k] + f.origin[k];
            p.fogRadius = f.radius;
        }
        // Between two frames, as far back towards the old one as it says.
        p.frame = readInt(e, _layout.frame);
        p.oldFrame = readInt(e, _layout.oldFrame);
        p.backLerp = readFloat(e, _layout.backLerp);
        const gfx::Vec3 lightAt = flags & refent::kUseLightingOrigin ? readVec(e, _layout.lightingOrigin) : origin;
        p.light = modelLight(grid, lightAt);
        if (shadows == 3 && (flags & refent::kShadowPlane)) {
            p.castsShadow = true;
            p.shadowTransform =
                gfx::multiply(p.transform, shadowProjection(axes, origin, readFloat(e, _layout.shadowPlane),
                                                            toEntitySpace(axes, p.light.direction)));
        }
        if (castsVolume(flags)) {
            p.castsVolume = true;
            p.toEntity = gfx::identity();
            p.entityToWorld = p.transform;
            p.entityLight = toEntitySpace(axes, p.light.direction);
        }
        if (const int32_t skin = readInt(e, _layout.customSkin); skin > 0 && !name(_handles.skins, skin).empty())
            p.skin = &_models.skin(name(_handles.skins, skin));
        // A shader in place of the model's own (explosions, shells), its
        // colour fading as the program says.
        if (const int32_t shader = readInt(e, _layout.customShader); shader > 0)
            p.shader = name(_handles.shaders, shader);
        p.color = entityColor(e);
        p.shaderTime = shaderTime(e, time);
        p.animFrame = animFrame(e);
        p.depthHack = flags & refent::kDepthHack;
        p.thirdPerson = flags & refent::kThirdPerson;
        p.firstPerson = flags & refent::kFirstPerson;
        _placed.push_back(p);
    }
}

bool SceneDrawer::placeGhoul2(const std::vector<uint8_t> &e, int32_t viewTime, const LightGrid &grid, float time) {
    // Each of the instance's models, posed by its game at the view's time:
    // placed by the entity (scaled as it says), then where it hangs in the
    // instance.
    std::vector<Ghoul2Pose> poses;
    if (!ghoul2Poses(readInt(e, _layout.ghoul2), viewTime, poses) || poses.empty())
        return false;
    const gfx::Vec3 origin = readVec(e, _layout.origin);
    const std::array<gfx::Vec3, 3> axes{readVec(e, _layout.axes), readVec(e, _layout.axes + 12),
                                        readVec(e, _layout.axes + 24)};
    const gfx::Mat4 placed = placement(origin, axes);
    gfx::Mat4 scaled = gfx::identity();
    if (_layout.modelScale) {
        const gfx::Vec3 scale = readVec(e, _layout.modelScale);
        for (size_t k = 0; k < 3; ++k)
            scaled[k * 5] = scale[k] != 0 ? scale[k] : 1;
    }
    const gfx::Mat4 entity = gfx::multiply(placed, scaled);
    const int32_t flags = readInt(e, _layout.flags);
    const gfx::Vec3 lightAt = flags & refent::kUseLightingOrigin ? readVec(e, _layout.lightingOrigin) : origin;
    const PointLight light = modelLight(grid, lightAt);
    // Shadow mode 3: laid flat in the entity's space, its bones and scale
    // already in the points as the original has them.
    const bool castsShadow = shadows == 3 && (flags & refent::kShadowPlane);
    const gfx::Mat4 flattened =
        castsShadow
            ? gfx::multiply(gfx::multiply(placed, shadowProjection(axes, origin, readFloat(e, _layout.shadowPlane),
                                                                   toEntitySpace(axes, light.direction))),
                            scaled)
            : gfx::Mat4{};
    const int32_t entitySkin = readInt(e, _layout.customSkin);
    for (Ghoul2Pose &pose : poses) {
        const int model = _models.load(pose.file);
        if (model < 0)
            continue;
        Placed p;
        p.model = model;
        gfx::Mat4 at = gfx::identity();
        for (size_t c = 0; c < 4; ++c)
            for (size_t r = 0; r < 3; ++r)
                at[c * 4 + r] = pose.placement[r * 4 + c];
        p.transform = gfx::multiply(entity, at);
        p.castsShadow = castsShadow;
        if (castsShadow)
            p.shadowTransform = gfx::multiply(flattened, at);
        // Shadow mode 2: its bones and scale already in the points.
        if (castsVolume(flags)) {
            p.castsVolume = true;
            p.toEntity = gfx::multiply(scaled, at);
            p.entityToWorld = placed;
            p.entityLight = toEntitySpace(axes, light.direction);
        }
        p.light = light;
        const int32_t skin = entitySkin > 0 ? entitySkin : pose.customSkin;
        if (skin > 0 && !name(_handles.skins, skin).empty())
            p.skin = &_models.skin(name(_handles.skins, skin));
        if (const int32_t shader = readInt(e, _layout.customShader); shader > 0)
            p.shader = name(_handles.shaders, shader);
        p.color = entityColor(e);
        p.shaderTime = shaderTime(e, time);
        p.animFrame = animFrame(e);
        p.depthHack = flags & refent::kDepthHack;
        p.thirdPerson = flags & refent::kThirdPerson;
        p.firstPerson = flags & refent::kFirstPerson;
        p.pose = std::make_shared<const Ghoul2Pose>(std::move(pose));
        // The entity's own sphere: its origin and radius (0x467c20).
        p.fogCenter = origin;
        p.fogRadius = readFloat(e, _layout.radius);
        _placed.push_back(std::move(p));
    }
    return true;
}

PointLight SceneDrawer::modelLight(const LightGrid &grid, const gfx::Vec3 &at) const {
    // Under the goggles, full light from all round and from the sun's
    // direction, its default (jk2sp.exe 0x470e46, 0x45da09); nothing else.
    if (_goggles) {
        PointLight full;
        full.ambient = full.directed = {255, 255, 255};
        const float len = std::sqrt(0.45f * 0.45f + 0.3f * 0.3f + 0.9f * 0.9f);
        full.direction = {0.45f / len, 0.3f / len, 0.9f / len};
        return full;
    }
    PointLight light = grid.sample(at);
    addDynamicLights(light, at);
    return light;
}

void SceneDrawer::addDynamicLights(PointLight &light, const gfx::Vec3 &at) const {
    // Each dynamic light adds to a model's directed light, from its
    // direction, as the original does (0x470464; 0x4806b4 in
    // multiplayer): 16 * radius^2 / distance^2 times its colour
    // (distances under 16 counted as 16), on the light grid's 0-255 scale.
    // Every light in the scene counts, however far, and the sum isn't
    // capped: only each vertex's light is, which lets a muzzle flash's
    // colour show on the gun.
    // The directions summed weighted by strength: the grid's by its
    // directed light's length.
    const float total = std::sqrt(light.directed[0] * light.directed[0] + light.directed[1] * light.directed[1] +
                                  light.directed[2] * light.directed[2]);
    gfx::Vec3 direction{};
    for (size_t k = 0; k < 3; ++k)
        direction[k] = light.direction[k] * total;
    bool any = false;
    for (const gfx::DynamicLight &l : _lights) {
        gfx::Vec3 d{l.origin[0] - at[0], l.origin[1] - at[1], l.origin[2] - at[2]};
        float dist = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (dist > 0)
            for (float &v : d)
                v /= dist;
        dist = std::max(dist, 16.0f);
        const float power = 16 * l.radius * l.radius / (dist * dist);
        for (size_t c = 0; c < 3; ++c) {
            light.directed[c] += power * l.color[c];
            direction[c] += d[c] * power;
        }
        any = true;
    }
    if (!any)
        return;
    const float len =
        std::sqrt(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);
    if (len > 1e-6f)
        for (size_t k = 0; k < 3; ++k)
            light.direction[k] = direction[k] / len;
}

int SceneDrawer::lodLevel(int model, int frame, const gfx::Vec3 &origin) const {
    // As the original: the model's radius as seen, as a share of half the
    // view's height (1 at most; 0 when it's at or behind the eye, as the
    // first-person weapon), picks the level: 1 - 5 times it, of the
    // levels there are; then the detail setting moves it further down.
    const int count = _models.lodCount(model);
    if (count < 2)
        return 0;
    const float dist =
        (origin[0] - _eye[0]) * _forward[0] + (origin[1] - _eye[1]) * _forward[1] + (origin[2] - _eye[2]) * _forward[2];
    const float seen = dist > 0 ? std::min(_models.radius(model, frame) * _focal / dist, 1.0f) : 0.0f;
    const float detail = seen > 0 ? 1 - seen * 5 : 0;
    const int level = std::clamp(int(detail * float(count)), 0, count - 1);
    return std::clamp(level + _models.lodBias(), 0, count - 1);
}

void SceneDrawer::preload() {
    if (_handles.models)
        for (int32_t h = 1; h <= int32_t(_handles.models->size()); ++h)
            modelId(h);
    if (_handles.skins)
        for (int32_t h = 1; h <= int32_t(_handles.skins->size()); ++h)
            _models.skin(_handles.skins->name(h));
}

int SceneDrawer::modelId(int32_t handle) {
    // The program's model handle to a loaded model, loaded on first use;
    // -1 if it can't be.
    if (handle <= 0)
        return -1;
    if (const auto it = _modelIds.find(handle); it != _modelIds.end()) {
        if (it->second < 0)
            _unloadable.insert(name(_handles.models, handle));
        return it->second;
    }
    const std::string &n = name(_handles.models, handle);
    int id = -1;
    if (n.size() > 4 &&
        (fs::toLower(n.substr(n.size() - 4)) == ".md3" || fs::toLower(n.substr(n.size() - 4)) == ".mdr"))
        id = _models.load(n);
    _modelIds[handle] = id;
    if (id < 0)
        _unloadable.insert(n);
    return id;
}

} // namespace reluva::idtech3
