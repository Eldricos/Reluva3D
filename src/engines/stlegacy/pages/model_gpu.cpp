// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/pages/model_gpu.h"

#include "common/text.h"

#include <algorithm>
#include <cmath>

namespace reluva::stlegacy {

namespace {

// The game's axes are Direct3D's, y up and left-handed; the viewer's are
// z up and right-handed, so y and z swap (as model_pages.cpp's toView).
gfx::Vec3 swapped(float x, float y, float z) {
    return {x, z, y};
}

gfx::Vec3 placed(const float *m, const float *p, bool point) {
    const float w = point ? 1.0f : 0.0f;
    return swapped(p[0] * m[0] + p[1] * m[3] + p[2] * m[6] + m[9] * w,
                   p[0] * m[1] + p[1] * m[4] + p[2] * m[7] + m[10] * w,
                   p[0] * m[2] + p[1] * m[5] + p[2] * m[8] + m[11] * w);
}

gfx::Vec3 unit(const gfx::Vec3 &v) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return l > 0 ? gfx::Vec3{v[0] / l, v[1] / l, v[2] / l} : gfx::Vec3{0, 0, 1};
}

} // namespace

std::string effectFor(const std::array<bool, 5> &slots, bool tangents, bool glowPass) {
    if (glowPass)
        return slots[kM3dGlow] ? "glow" : "blackzfill";
    std::string name = "diffuse";
    if (slots[kM3dNormal] && tangents)
        name += "bump";
    if (slots[kM3dSpecular])
        name += "specular";
    if (slots[kM3dDetail])
        name += "detail";
    return name;
}

Error GpuModel::begin(gfx::Renderer3D &renderer, TextureCache &textures) {
    clear();
    _renderer = &renderer;
    _textures = &textures;
    if (Error err = createEffectPrograms(renderer, _programs))
        return err;
    PostSettings settings;
    // The shipped config.cfg's glow scale (g_fGlowScale).
    settings.glowScale = 1.1f;
    return _post.create(renderer, _programs, renderer.width(), renderer.height(), settings);
}

void GpuModel::clear() {
    if (!_renderer)
        return;
    for (const Group &g : _groups)
        _renderer->destroyMesh(g.mesh);
    for (const auto &[name, id] : _gpuTextures)
        if (id)
            _renderer->destroyTexture(id);
    for (const auto &[size, id] : _shadowMaps)
        _renderer->destroyTexture(id);
    _post.destroy();
    destroyEffectPrograms(*_renderer, _programs);
    _groups.clear();
    _gpuTextures.clear();
    _shadowMaps.clear();
    _stats = {};
    _effectCounts.clear();
    _triangles = 0;
    _renderer = nullptr;
}

gfx::TextureId GpuModel::texture(const std::string &name) {
    if (name.empty())
        return 0;
    const std::string key = text::toLower(name);
    const auto it = _gpuTextures.find(key);
    if (it != _gpuTextures.end())
        return it->second;
    gfx::TextureId id = 0;
    if (const image::Image *img = _textures->find(name)) {
        gfx::TextureParams p;
        if (_renderer->createTexture(img->w, img->h, img->rgba.data(), p, id))
            id = 0;
    }
    _gpuTextures[key] = id;
    return id;
}

void GpuModel::addMesh(const M3dMesh &mesh, const float *place, const M3dModel *model,
                       const std::vector<std::array<std::string, 5>> &textures) {
    if (!_renderer)
        return;
    const size_t positions = mesh.positions.size() / 3;
    const size_t normals = mesh.normals.size() / 3;
    const size_t coords = mesh.texcoords.size() / 2;
    // The loader turns the normals round before 2.03 (m3d.h).
    const float sign = model && model->version < 2.03f ? -1.0f : 1.0f;
    for (size_t gi = 0; gi < mesh.groups.size(); ++gi) {
        const M3dFaceGroup &g = mesh.groups[gi];
        std::vector<gfx::Vertex> v;
        std::vector<gfx::Tangent> t;
        v.reserve(g.vertices.size());
        const bool hasTangents = g.tangents.size() >= g.vertices.size() * 6 && !g.vertices.empty();
        for (size_t i = 0; i < g.vertices.size(); ++i) {
            const M3dVertex &mv = g.vertices[i];
            gfx::Vertex out{};
            if (mv.position < positions) {
                const gfx::Vec3 p = placed(place, &mesh.positions[size_t(mv.position) * 3], true);
                std::copy(p.begin(), p.end(), out.pos);
            }
            if (mv.texcoord < coords) {
                out.uv[0] = mesh.texcoords[size_t(mv.texcoord) * 2];
                out.uv[1] = mesh.texcoords[size_t(mv.texcoord) * 2 + 1];
            }
            if (mv.normal < normals) {
                const float *n = &mesh.normals[size_t(mv.normal) * 3];
                const float s[3] = {n[0] * sign, n[1] * sign, n[2] * sign};
                const gfx::Vec3 w = unit(placed(place, s, false));
                std::copy(w.begin(), w.end(), out.normal);
            }
            std::fill(std::begin(out.color), std::end(out.color), uint8_t(255));
            v.push_back(out);
            if (hasTangents) {
                gfx::Tangent tan{};
                const gfx::Vec3 a = unit(placed(place, &g.tangents[i * 6], false));
                const gfx::Vec3 b = unit(placed(place, &g.tangents[i * 6 + 3], false));
                std::copy(a.begin(), a.end(), tan.tangent);
                std::copy(b.begin(), b.end(), tan.binormal);
                t.push_back(tan);
            }
        }
        std::vector<uint32_t> idx;
        for (size_t f = 0; f + 2 < g.indices.size(); f += 3)
            if (g.indices[f] < v.size() && g.indices[f + 1] < v.size() && g.indices[f + 2] < v.size())
                idx.insert(idx.end(), {g.indices[f], g.indices[f + 1], g.indices[f + 2]});
        if (idx.empty())
            continue;
        if (normals == 0) {
            // None stored: each vertex the sum of its faces'.
            std::vector<gfx::Vec3> sum(v.size(), gfx::Vec3{0, 0, 0});
            for (size_t f = 0; f < idx.size(); f += 3) {
                const float *a = v[idx[f]].pos;
                const float *b = v[idx[f + 1]].pos;
                const float *c = v[idx[f + 2]].pos;
                const gfx::Vec3 e1{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const gfx::Vec3 e2{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const gfx::Vec3 n{e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                                  e1[0] * e2[1] - e1[1] * e2[0]};
                for (size_t k = 0; k < 3; ++k)
                    for (size_t c2 = 0; c2 < 3; ++c2)
                        sum[idx[f + k]][c2] += n[c2];
            }
            for (size_t i = 0; i < v.size(); ++i) {
                const gfx::Vec3 n = unit(sum[i]);
                std::copy(n.begin(), n.end(), v[i].normal);
            }
        }
        if (!hasTangents)
            t = gfx::computeTangents(v, idx);
        Group group;
        if (_renderer->createMesh(v, idx, t, group.mesh))
            continue;
        group.indices = uint32_t(idx.size());
        _triangles += idx.size() / 3;
        std::array<bool, 5> slots{};
        for (size_t s = 0; s < 5; ++s) {
            const std::string &name = gi < textures.size() ? textures[gi][s] : std::string();
            group.textures[s] = texture(name);
            slots[s] = group.textures[s] != 0;
        }
        group.effect = findEffect(effectFor(slots, true, false));
        group.glow = findEffect(effectFor(slots, true, true));
        if (!group.effect)
            group.effect = findEffect("Diffuse");
        group.alpha = text::equalsIgnoreCase(g.effect, "alpha") || text::equalsIgnoreCase(g.effect, "alphathreshold");
        group.additive = text::equalsIgnoreCase(g.effect, "additive");
        // The mesh's cull byte: 0 none; 1 Direct3D's CCW, 2 its CW, each
        // the other way round where the node's place mirrors it
        // (0x569cc0's choice). Its CCW is Reluva's back faces.
        const float det = place[0] * (place[4] * place[8] - place[5] * place[7]) -
                          place[1] * (place[3] * place[8] - place[5] * place[6]) +
                          place[2] * (place[3] * place[7] - place[4] * place[6]);
        if (mesh.cull == 0)
            group.cull = gfx::Cull::kNone;
        else
            group.cull = (mesh.cull == 2) != (det < 0) ? gfx::Cull::kFront : gfx::Cull::kBack;
        if (model)
            for (const M3dMaterial &m : model->materials)
                if (text::equalsIgnoreCase(m.name, g.material)) {
                    group.ambient = {m.ambient[0], m.ambient[1], m.ambient[2], 1};
                    group.diffuse = {m.diffuse[0], m.diffuse[1], m.diffuse[2], 1};
                    group.specular = {m.specular[0], m.specular[1], m.specular[2], 1};
                    group.power = m.power;
                    break;
                }
        ++_effectCounts[group.effect->name];
        _groups.push_back(group);
    }
}

void GpuModel::drawGroup(const Group &g, const EffectInfo &effect, const EffectInputs &base) {
    EffectInputs in = base;
    in.game.cull = g.cull;
    in.textures[size_t(EffectTexture::kDiffuse)] = g.textures[kM3dDiffuse];
    in.textures[size_t(EffectTexture::kNormal)] = g.textures[kM3dNormal];
    in.textures[size_t(EffectTexture::kSpecular)] = g.textures[kM3dSpecular];
    in.textures[size_t(EffectTexture::kDetail)] = g.textures[kM3dDetail];
    in.ambient = g.ambient;
    in.diffuse = g.diffuse;
    in.specular = g.specular;
    in.power = g.power;
    in.useTextureAlpha = g.alpha;
    if (g.alpha) {
        in.game.blend = true;
        in.game.src = gfx::Blend::kSrcAlpha;
        in.game.dst = gfx::Blend::kOneMinusSrcAlpha;
    } else if (g.additive) {
        in.game.blend = true;
        in.game.src = gfx::Blend::kOne;
        in.game.dst = gfx::Blend::kOne;
        in.game.depthWrite = false;
    }
    if (&effect == g.glow) {
        // The glow texture in the diffuse's place, whole: what the game sets
        // the glow's colour (Mad3D_MaterialAmbientColor) to in this pass
        // isn't traced.
        in.textures[size_t(EffectTexture::kDiffuse)] = g.textures[kM3dGlow];
        in.ambient = {1, 1, 1, 1};
    }
    const EffectTechnique *picked = chooseTechnique(effect, _detail);
    const EffectTechnique &technique = picked ? *picked : effect.low();
    const int passes = effectPassCount(technique, in.lightCount);
    for (int n = 0; n < passes; ++n) {
        EffectUniforms u;
        gfx::DrawCall call;
        effectCall(effect, technique, n, in, _programs, u, call);
        call.mesh = g.mesh;
        call.indexCount = g.indices;
        _renderer->draw(call);
        ++_stats.draws;
        ++_stats.passes;
    }
}

gfx::TextureId GpuModel::drawShadow(int size, const ShadowView &light) {
    gfx::TextureId &map = _shadowMaps[size];
    if (!map) {
        gfx::RenderTargetParams p;
        p.format = gfx::TextureFormat::kR32Float;
        p.nearest = true;
        // CreateTexture(size, size, 1, render target, D3DFMT_R32F) (0x580320).
        if (!_renderer->hasRenderTargets() || _renderer->createRenderTarget(size, size, p, map)) {
            _shadowMaps.erase(size);
            return 0;
        }
    }
    // Cleared to 0, which the lookup takes as nothing drawn (0x5809b0's
    // clear of colour and depth).
    const Color none{0, 0, 0};
    _renderer->setRenderTarget(map, &none);
    _renderer->setView(light.viewProj, light.eye);
    _renderer->setViewport(0, 0, size, size);
    const EffectInfo &zwrite = *findEffect("ZWrite");
    EffectInputs in;
    for (const Group &g : _groups) {
        if (g.alpha || g.additive)
            continue;
        EffectUniforms u;
        gfx::DrawCall call;
        effectCall(zwrite, 0, in, _programs, u, call);
        call.mesh = g.mesh;
        call.indexCount = g.indices;
        _renderer->draw(call);
        ++_stats.draws;
        ++_stats.shadowDraws;
    }
    _renderer->setRenderTarget(0);
    return map;
}

void GpuModel::draw(const GpuView &view, Color background, const Surface *overlay) {
    if (!_renderer)
        return;
    EffectInputs base;
    // A light far off the way the software view's comes from, reaching
    // the whole model whole.
    EffectLight &key = base.lights[0];
    const float far = view.radius * 20;
    key.position = {view.centre[0] + view.toLight[0] * far, view.centre[1] + view.toLight[1] * far,
                    view.centre[2] + view.toLight[2] * far};
    key.color = {1, 1, 1};
    key.reach = far * 2;
    key.fade = far;
    // And a dimmer one from the other side, so that what faces away isn't
    // the material's ambient alone: the viewer's, not the game's lighting.
    EffectLight &fill = base.lights[1];
    fill = key;
    fill.position = {view.centre[0] - view.toLight[0] * far, view.centre[1] - view.toLight[1] * far,
                     view.centre[2] + view.toLight[2] * far};
    fill.color = {0.35f, 0.35f, 0.4f};
    base.lightCount = 2;
    const size_t postDraws = _post.draws();
    _stats = {};
    _renderer->beginFrame(view.viewProj, view.eye, background);
    // The model its own receiver, with nothing else to cast: drawn into
    // its map only at the cutoff's size and more (0x581231), as nothing is
    // drawn without casters otherwise. The light's view by the key light.
    const int size = shadowMapSize(_detail, view.screenSize);
    const ShadowView light = shadowView(view.toLight, view.centre, view.radius, {0, 0, 1});
    if (size > 0 && receiverInMap(view.screenSize))
        if (const gfx::TextureId map = drawShadow(size, light)) {
            base.shadow = light.viewProj;
            base.shadowSize = size;
            base.textures[size_t(EffectTexture::kShadow)] = map;
            // The flag that draws the shadow pass for the first light (inferred).
            key.flag = true;
            _stats.shadowSize = size;
        }
    _renderer->setView(view.viewProj, view.eye);
    _renderer->setViewport(0, 0, view.width, view.height);
    // The opaque first, then what's blended over them.
    for (int blended = 0; blended < 2; ++blended)
        for (const Group &g : _groups)
            if ((g.alpha || g.additive) == bool(blended))
                drawGroup(g, *g.effect, base);
    if (_post.active()) {
        _post.copyScene();
        _post.beginGlows();
        _renderer->setView(view.viewProj, view.eye);
        _renderer->setViewport(0, 0, view.width, view.height);
        for (const Group &g : _groups)
            if (g.glow)
                drawGroup(g, *g.glow, base);
        _post.endGlows();
        _post.bloom();
    }
    _stats.draws += _post.draws() - postDraws;
    _stats.targets = _post.targets() + _shadowMaps.size();
    _renderer->endFrame(overlay);
}

} // namespace reluva::stlegacy
