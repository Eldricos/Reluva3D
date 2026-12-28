// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/model_gpu.h"

#include "common/text.h"
#include "engines/stlegacy/render/lights.h"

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

Xform Xform::then(const Xform &outer) const {
    Xform r;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col)
            r.m[size_t(row * 3 + col)] = m[size_t(row * 3)] * outer.m[size_t(col)] +
                                         m[size_t(row * 3 + 1)] * outer.m[size_t(3 + col)] +
                                         m[size_t(row * 3 + 2)] * outer.m[size_t(6 + col)];
    const std::array<float, 3> t = outer.apply(&m[9]);
    r.m[9] = t[0];
    r.m[10] = t[1];
    r.m[11] = t[2];
    return r;
}

std::vector<Xform> placeNodes(const M3dModel &model) {
    std::vector<Xform> world(model.nodes.size());
    std::vector<int> state(model.nodes.size(), 0); // 0 to do, 1 doing, 2 done
    const auto place = [&](auto &self, int n) -> void {
        if (state[size_t(n)] == 2)
            return;
        Xform local;
        std::copy(std::begin(model.nodes[size_t(n)].transform), std::end(model.nodes[size_t(n)].transform),
                  local.m.begin());
        const int parent = model.nodes[size_t(n)].parent;
        state[size_t(n)] = 1;
        if (parent >= 0 && parent < int(model.nodes.size()) && state[size_t(parent)] != 1) {
            self(self, parent);
            world[size_t(n)] = local.then(world[size_t(parent)]);
        } else {
            world[size_t(n)] = local;
        }
        state[size_t(n)] = 2;
    };
    for (size_t n = 0; n < model.nodes.size(); ++n)
        place(place, int(n));
    return world;
}

std::vector<int> modelLods(const M3dModel &model) {
    std::vector<int> lods;
    const int geometry = m3dFindNode(model, "geometry");
    if (geometry >= 0)
        for (const int c : m3dChildren(model, geometry))
            if (text::equalsIgnoreCase(model.nodes[size_t(c)].name.substr(0, 3), "lod"))
                lods.push_back(c);
    return lods;
}

bool shownAtLod(const M3dModel &model, const std::vector<int> &lods, size_t lod, int n) {
    if (lod >= lods.size())
        return true;
    for (int at = n, steps = 0; at >= 0 && steps < 256; at = model.nodes[size_t(at)].parent, ++steps)
        if (std::find(lods.begin(), lods.end(), at) != lods.end())
            return at == lods[lod];
    return true;
}

std::vector<std::array<std::string, 5>> modelTextures(const GameFiles &files, const M3dMesh &mesh, bool textured) {
    std::vector<std::array<std::string, 5>> out;
    for (const M3dFaceGroup &g : mesh.groups) {
        std::array<std::string, 5> names;
        if (textured) {
            for (size_t s = 0; s < 5 && s < g.textures.size(); ++s)
                names[s] = g.textures[s].name;
            if (names[kM3dDiffuse].empty() && !mesh.oldTextures.empty())
                names[kM3dDiffuse] = mesh.oldTextures[0].name;
            if (names[kM3dGlow].empty() && !names[kM3dDiffuse].empty() &&
                files.findTexture(names[kM3dDiffuse] + "_Glow"))
                names[kM3dGlow] = names[kM3dDiffuse] + "_Glow";
        }
        out.push_back(names);
    }
    return out;
}

gfx::Mat4 viewerMatrix(const float *m) {
    // Point p's game coordinates are q = (p.x, p.z, p.y); placed, q R + t,
    // back again: so the viewer's row k, column l is R's row swap(l),
    // column swap(k).
    static constexpr size_t kSwap[3] = {0, 2, 1};
    gfx::Mat4 out = gfx::identity();
    for (size_t k = 0; k < 3; ++k) {
        for (size_t l = 0; l < 3; ++l)
            out[l * 4 + k] = m[kSwap[l] * 3 + kSwap[k]];
        out[12 + k] = m[9 + kSwap[k]];
    }
    return out;
}

bool parsePixelShaders(std::string_view name, PixelShaders &out) {
    for (const PixelShaders s : {PixelShaders::kPs2b, PixelShaders::kPs20, PixelShaders::kPs11})
        if (text::equalsIgnoreCase(name, pixelShadersName(s))) {
            out = s;
            return true;
        }
    return false;
}

const char *pixelShadersName(PixelShaders shaders, bool profile) {
    switch (shaders) {
    case PixelShaders::kPs11:
        return profile ? "ps_1_1" : "ps11";
    case PixelShaders::kPs20:
        return profile ? "ps_2_0" : "ps20";
    case PixelShaders::kPs2b:
        break;
    }
    return profile ? "ps_2_b" : "ps2b";
}

std::string gpuCardNote(const GpuModel &gpu) {
    if (gpu.shaders() == PixelShaders::kPs2b)
        return "";
    std::string out = text::format(", for a card with %s", pixelShadersName(gpu.shaders(), true));
    if (const size_t n = gpu.undrawable())
        out += text::format(", %zu groups with no technique it validates, not drawn", n);
    return out;
}

PixelShaders nextShaders(PixelShaders shaders) {
    switch (shaders) {
    case PixelShaders::kPs2b:
        return PixelShaders::kPs20;
    case PixelShaders::kPs20:
        return PixelShaders::kPs11;
    case PixelShaders::kPs11:
        break;
    }
    return PixelShaders::kPs2b;
}

Error GpuModel::begin(gfx::Renderer3D &renderer, TextureCache &textures) {
    clear();
    _renderer = &renderer;
    _textures = &textures;
    if (Error err = createEffectPrograms(renderer, _programs))
        return err;
    _parts = 1;
    PostSettings settings;
    // The shipped config.cfg's glow scale (g_fGlowScale).
    settings.glowScale = 1.1f;
    settings.shaders = _shaders;
    return _post.create(renderer, _programs, renderer.width(), renderer.height(), settings);
}

size_t GpuModel::addPart() {
    return _parts++;
}

size_t GpuModel::undrawable() const {
    size_t n = 0;
    for (const Group &g : _groups)
        n += !chooseTechnique(*g.effect, _detail, _shaders);
    return n;
}

void GpuModel::clear() {
    if (!_renderer)
        return;
    for (const Group &g : _groups)
        _renderer->destroyMesh(g.mesh);
    for (const auto &[name, id] : _gpuTextures)
        if (id)
            _renderer->destroyTexture(id);
    for (const auto &[size, maps] : _shadowMaps)
        for (const gfx::TextureId id : maps)
            _renderer->destroyTexture(id);
    _post.destroy();
    destroyEffectPrograms(*_renderer, _programs);
    _groups.clear();
    _instances.clear();
    _parts = 0;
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
        group.part = _parts ? _parts - 1 : 0;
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
    // The scene's ambient (zero without one) with the material's (0x56a110).
    in.ambient = materialAmbient({base.ambient[0], base.ambient[1], base.ambient[2]}, g.ambient);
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
    const EffectTechnique *technique = chooseTechnique(effect, _detail, _shaders);
    if (!technique) {
        ++_stats.undrawn;
        return;
    }
    const int passes = effectPassCount(*technique, in.lightCount);
    for (int n = 0; n < passes; ++n) {
        EffectUniforms u;
        gfx::DrawCall call;
        effectCall(effect, *technique, n, in, _programs, u, call, &_states);
        call.mesh = g.mesh;
        call.indexCount = g.indices;
        _renderer->draw(call);
        ++_stats.draws;
        ++_stats.passes;
    }
}

gfx::TextureId GpuModel::shadowMap(int size, size_t k) {
    std::vector<gfx::TextureId> &maps = _shadowMaps[size];
    while (maps.size() <= k) {
        gfx::RenderTargetParams p;
        p.format = gfx::TextureFormat::kR32Float;
        p.nearest = true;
        gfx::TextureId map = 0;
        // CreateTexture(size, size, 1, render target, D3DFMT_R32F) (0x580320),
        // kept for the next frames as the program keeps its free list.
        if (!_renderer->hasRenderTargets() || _renderer->createRenderTarget(size, size, p, map))
            return 0;
        maps.push_back(map);
    }
    return maps[k];
}

void GpuModel::drawShadow(gfx::TextureId map, int size, const ShadowView &light,
                          const std::vector<GpuInstance> &instances, const std::vector<size_t> &drawn) {
    // Cleared to 0, which the lookup takes as nothing drawn (0x5809b0's
    // clear of colour and depth).
    const Color none{0, 0, 0};
    _renderer->setRenderTarget(map, &none);
    _renderer->setView(light.viewProj, light.eye);
    _renderer->setViewport(0, 0, size, size);
    const EffectInfo &zwrite = *findEffect("ZWrite");
    for (const size_t i : drawn) {
        EffectInputs in;
        in.world = instances[i].world;
        for (const Group &g : _groups) {
            if (g.part != instances[i].part || g.alpha || g.additive)
                continue;
            EffectUniforms u;
            gfx::DrawCall call;
            effectCall(zwrite, zwrite.low(), 0, in, _programs, u, call, &_states);
            call.mesh = g.mesh;
            call.indexCount = g.indices;
            _renderer->draw(call);
            ++_stats.draws;
            ++_stats.shadowDraws;
        }
    }
    _renderer->setRenderTarget(0);
}

EffectInputs GpuModel::instanceInputs(const GpuInstance &instance, const Shadow &shadow) const {
    EffectInputs in;
    in.world = instance.world;
    in.lights = instance.lights;
    in.lightCount = instance.lightCount;
    in.ambient = {instance.ambient[0], instance.ambient[1], instance.ambient[2], 1};
    if (shadow.size > 0) {
        in.shadow = shadow.viewProj;
        in.shadowSize = shadow.size;
        in.textures[size_t(EffectTexture::kShadow)] = shadow.map;
    }
    return in;
}

void GpuModel::draw(const GpuView &view, Color background, const Surface *overlay,
                    const std::function<void()> &annotate) {
    if (!_renderer)
        return;
    // Without a scene, part 0 alone: lit by a light far off the way the
    // software view's comes from, reaching the whole model whole, and a
    // dimmer one from the other side, so that what faces away isn't the
    // material's ambient alone (the viewer's, not the game's lighting).
    std::vector<GpuInstance> alone;
    const bool scene = !_instances.empty();
    if (!scene) {
        GpuInstance one;
        one.centre = view.centre;
        one.radius = view.radius;
        one.toLight = view.toLight;
        one.shadowed = true;
        EffectLight &key = one.lights[0];
        const float far = view.radius * 20;
        key.position = {view.centre[0] + view.toLight[0] * far, view.centre[1] + view.toLight[1] * far,
                        view.centre[2] + view.toLight[2] * far};
        key.color = {1, 1, 1};
        key.reach = far * 2;
        key.fade = far;
        EffectLight &fill = one.lights[1];
        fill = key;
        fill.position = {view.centre[0] - view.toLight[0] * far, view.centre[1] - view.toLight[1] * far,
                         view.centre[2] + view.toLight[2] * far};
        fill.color = {0.35f, 0.35f, 0.4f};
        one.lightCount = 2;
        alone.push_back(one);
    }
    std::vector<GpuInstance> &instances = scene ? _instances : alone;
    const size_t postDraws = _post.draws();
    _stats = {};
    _stats.objects =
        size_t(std::count_if(instances.begin(), instances.end(), [](const GpuInstance &i) { return i.visible; }));
    _states.reset();
    _renderer->beginFrame(view.viewProj, view.eye, background);

    // The shadow maps, every receiver's before the scene (0x581100): sized
    // by how big it is on the screen, by the shadow light's view of it,
    // the others in that view drawn into it, and itself at the cutoff's
    // size and more.
    std::vector<ShadowObject> objects;
    for (const GpuInstance &i : instances)
        objects.push_back({i.centre, i.radius, i.casts, false});
    std::vector<Shadow> shadows(instances.size());
    std::map<int, size_t> used;
    for (size_t r = 0; r < instances.size(); ++r) {
        const GpuInstance &in = instances[r];
        if (!in.visible || !in.shadowed)
            continue;
        float screen = view.screenSize;
        if (scene) {
            const float dx = in.centre[0] - view.eye[0];
            const float dy = in.centre[1] - view.eye[1];
            const float dz = in.centre[2] - view.eye[2];
            screen = shadowScreenSize(in.radius, std::sqrt(dx * dx + dy * dy + dz * dz), view.fovY, view.height);
        }
        const int size = shadowMapSize(_detail, screen);
        if (size <= 0)
            continue;
        const ShadowView light = shadowView(in.toLight, in.centre, in.radius, {0, 0, 1});
        const bool small = !receiverInMap(screen);
        std::vector<size_t> drawn = shadowCasters(light, objects, r, small);
        const size_t casters = drawn.size();
        if (!small)
            drawn.push_back(r);
        if (drawn.empty())
            continue;
        const gfx::TextureId map = shadowMap(size, used[size]++);
        if (!map)
            continue;
        drawShadow(map, size, light, instances, drawn);
        shadows[r] = {map, light.viewProj, size};
        ++_stats.shadowMaps;
        _stats.casters += casters;
        _stats.shadowSize = std::max(_stats.shadowSize, size);
        // The flag that draws the shadow pass for the first light: the
        // viewer's own key light where it drew a map (inferred).
        if (!scene)
            instances[r].lights[0].flag = true;
    }
    _renderer->setView(view.viewProj, view.eye);
    _renderer->setViewport(0, 0, view.width, view.height);
    // The opaque first, then what's blended over them.
    for (int blended = 0; blended < 2; ++blended)
        for (size_t i = 0; i < instances.size(); ++i) {
            if (!instances[i].visible)
                continue;
            const EffectInputs base = instanceInputs(instances[i], shadows[i]);
            for (const Group &g : _groups)
                if (g.part == instances[i].part && (g.alpha || g.additive) == bool(blended))
                    drawGroup(g, *g.effect, base);
        }
    if (_post.active()) {
        _post.copyScene();
        _post.beginGlows();
        _renderer->setView(view.viewProj, view.eye);
        _renderer->setViewport(0, 0, view.width, view.height);
        for (size_t i = 0; i < instances.size(); ++i) {
            if (!instances[i].visible)
                continue;
            const EffectInputs base = instanceInputs(instances[i], shadows[i]);
            for (const Group &g : _groups)
                if (g.part == instances[i].part && g.glow)
                    drawGroup(g, *g.glow, base);
        }
        _post.endGlows();
        _post.bloom();
    }
    _stats.draws += _post.draws() - postDraws;
    size_t maps = 0;
    for (const auto &[size, list] : _shadowMaps)
        maps += list.size();
    _stats.targets = _post.targets() + maps;
    if (annotate)
        annotate();
    _renderer->endFrame(overlay);
}

} // namespace reluva::stlegacy
