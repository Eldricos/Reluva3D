// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/render/map_gpu.h"

#include "common/events.h"
#include "common/maths.h"
#include "common/text.h"
#include "engines/stlegacy/formats/odf.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace reluva::stlegacy {

namespace {

// A dlight's and an ambientlight's colour, as fractions: the three floats
// GameObject's save writes after its other fields when the definition has
// a light (0x489682), its records 23 to 25. Every light of the install's
// maps has them there.
constexpr size_t kLightColorRecord = 23;

bool readColor(const SolMap &map, const SolObject &o, const std::vector<uint8_t> &bytes, gfx::Vec3 &out) {
    if (o.firstRecord + kLightColorRecord + 3 > map.records.size())
        return false;
    for (size_t k = 0; k < 3; ++k) {
        const SolRecord &r = map.records[o.firstRecord + kLightColorRecord + k];
        if (r.type != kSolFloat || r.size != 4 || r.offset + 4 > bytes.size())
            return false;
        std::memcpy(&out[k], &bytes[r.offset], 4);
    }
    return true;
}

float brightness(const SceneLight &l) {
    return l.color[0] + l.color[1] + l.color[2];
}

gfx::Vec3 placed(const gfx::Mat4 &m, const gfx::Vec3 &p) {
    return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
            m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
}

} // namespace

void GpuMap::load(const GameFiles &files, const SolMap &map, const std::vector<uint8_t> &bytes) {
    *this = GpuMap{};
    std::map<std::string, size_t> byPath; // lower case -> _models index
    for (size_t i = 0; i < map.objects.size(); ++i) {
        const SolObject &o = map.objects[i];
        OdfObject def;
        const bool defined = !files.readOdf(o.odf, def);
        const std::string name = text::toLower(o.odf);
        SceneLight light;
        light.position = viewerAxes(&o.transform[9]);
        light.forward = viewerAxes(&o.transform[6]);
        // By the definition's name, as the definition loader makes them
        // (0x4c8ce0 for dlight, 0x4c8d1c for ambientlight).
        if (name == "dlight" || name == "ambientlight") {
            light.kind = name == "dlight" ? SceneLightKind::kDirected : SceneLightKind::kAmbient;
            if (readColor(map, o, bytes, light.color))
                _lights.push_back(light);
        } else if (const std::string *color = defined ? def.table.find("pointLightColor") : nullptr) {
            // Read as three integers (0x62ca60 with "%d%d%d"); taken as 0
            // to 255, which isn't traced.
            int32_t c[3] = {0, 0, 0};
            odfIntegers(*color, c, 3);
            light.color = {float(c[0]) / 255, float(c[1]) / 255, float(c[2]) / 255};
            if (const std::string *start = def.table.find("pointLightStart"))
                light.start = odfReal(*start);
            if (const std::string *range = def.table.find("pointLightRange"))
                light.range = odfReal(*range);
            _lights.push_back(light);
        }
        std::string modelName = o.odf;
        if (const std::string *base = defined ? def.table.find("baseName") : nullptr)
            modelName = odfQuoted(*base).value_or(*base);
        const std::optional<std::string> path = files.findModel(modelName);
        if (!path) {
            ++_withoutModel;
            continue;
        }
        auto [at, added] = byPath.emplace(text::toLower(*path), _models.size());
        if (added) {
            Model m;
            m.path = *path;
            std::vector<uint8_t> file;
            if (files.read(*path, file) || readM3d(file, m.model)) {
                byPath.erase(at);
                ++_withoutModel;
                continue;
            }
            m.nodes = placeNodes(m.model);
            // The first level of detail, whatever the distance: which the
            // program draws at which isn't traced for the maps.
            const std::vector<int> lods = modelLods(m.model);
            float lo[3] = {1e30f, 1e30f, 1e30f};
            float hi[3] = {-1e30f, -1e30f, -1e30f};
            for (size_t n = 0; n < m.model.nodes.size(); ++n) {
                const int mesh = m.model.nodes[n].mesh;
                if (mesh < 0 || size_t(mesh) >= m.model.meshes.size() || !shownAtLod(m.model, lods, 0, int(n)))
                    continue;
                m.meshes.push_back(int(n));
                const M3dMesh &mm = m.model.meshes[size_t(mesh)];
                for (size_t p = 0; p + 2 < mm.positions.size(); p += 3) {
                    const std::array<float, 3> g = m.nodes[n].apply(&mm.positions[p]);
                    const gfx::Vec3 v = viewerAxes(g.data());
                    for (size_t k = 0; k < 3; ++k) {
                        lo[k] = std::min(lo[k], v[k]);
                        hi[k] = std::max(hi[k], v[k]);
                    }
                }
            }
            if (lo[0] <= hi[0]) {
                m.centre = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
                const float dx = hi[0] - lo[0];
                const float dy = hi[1] - lo[1];
                const float dz = hi[2] - lo[2];
                m.radius = std::max(0.5f * std::sqrt(dx * dx + dy * dy + dz * dz), 1.0f);
            }
            _models.push_back(std::move(m));
        }
        Object ob;
        ob.index = i;
        ob.model = at->second;
        ob.world = viewerMatrix(o.transform);
        ob.centre = placed(ob.world, _models[ob.model].centre);
        ob.radius = _models[ob.model].radius;
        _objects.push_back(ob);
    }
    for (const SceneLightKind kind : {SceneLightKind::kDirected, SceneLightKind::kPoint}) {
        for (size_t i = 0; i < _lights.size(); ++i)
            if (_lights[i].kind == kind &&
                (_shadowLight < 0 || brightness(_lights[i]) > brightness(_lights[size_t(_shadowLight)])))
                _shadowLight = int(i);
        if (_shadowLight >= 0)
            break;
    }
}

std::array<size_t, 3> GpuMap::lightCounts() const {
    std::array<size_t, 3> n{};
    for (const SceneLight &l : _lights)
        ++n[l.kind == SceneLightKind::kDirected ? 0 : l.kind == SceneLightKind::kPoint ? 1 : 2];
    return n;
}

void GpuMap::addParts(GpuModel &gpu, const GameFiles &files, bool textured) const {
    for (size_t i = 0; i < _models.size(); ++i) {
        if (i > 0)
            gpu.addPart();
        const Model &m = _models[i];
        for (const int n : m.meshes) {
            const M3dMesh &mesh = m.model.meshes[size_t(m.model.nodes[size_t(n)].mesh)];
            gpu.addMesh(mesh, m.nodes[size_t(n)].m.data(), &m.model, modelTextures(files, mesh, textured));
        }
    }
}

void GpuMap::place(size_t i, const float *transform, float scale) {
    if (i >= _objects.size())
        return;
    Object &o = _objects[i];
    o.world = viewerMatrix(transform);
    for (size_t k = 0; k < 12; ++k)
        if (k % 4 != 3)
            o.world[k] *= scale;
    o.centre = placed(o.world, _models[o.model].centre);
    o.radius = _models[o.model].radius * scale;
}

void GpuMap::addInstances(GpuModel &gpu, const gfx::Mat4 &viewProj) const {
    gpu.clearInstances();
    const gfx::Vec3 ambient = sceneAmbient(_lights);
    for (const Object &o : _objects) {
        GpuInstance in;
        in.part = o.model;
        in.world = o.world;
        in.centre = o.centre;
        in.radius = o.radius;
        in.lightCount = uint8_t(gatherLights(_lights, _shadowLight, o.centre, o.radius, in.lights));
        in.ambient = ambient;
        if (_shadowLight >= 0) {
            const SceneLight &l = _lights[size_t(_shadowLight)];
            in.shadowed = true;
            if (l.kind == SceneLightKind::kDirected) {
                in.toLight = {-l.forward[0], -l.forward[1], -l.forward[2]};
            } else {
                const gfx::Vec3 d{l.position[0] - o.centre[0], l.position[1] - o.centre[1],
                                  l.position[2] - o.centre[2]};
                const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                in.shadowed = len > 0;
                if (len > 0)
                    in.toLight = {d[0] / len, d[1] / len, d[2] / len};
            }
            const float len = std::sqrt(in.toLight[0] * in.toLight[0] + in.toLight[1] * in.toLight[1] +
                                        in.toLight[2] * in.toLight[2]);
            if (len > 0)
                for (float &c : in.toLight)
                    c /= len;
            else
                in.shadowed = false;
        }
        in.visible = sphereInView(viewProj, o.centre, o.radius);
        gpu.addInstance(in);
    }
}

bool sphereInView(const gfx::Mat4 &m, const gfx::Vec3 &c, float radius) {
    // Each plane a row of clip space added to or taken from w's: x, y and
    // z between -w and w (0 to w for z on Vulkan's depth is within this).
    const auto row = [&](size_t r) { return std::array<float, 4>{m[r], m[4 + r], m[8 + r], m[12 + r]}; };
    const std::array<float, 4> w = row(3);
    for (size_t r = 0; r < 3; ++r)
        for (const float sign : {1.0f, -1.0f}) {
            const std::array<float, 4> a = row(r);
            float p[4];
            for (size_t k = 0; k < 4; ++k)
                p[k] = w[k] + sign * a[k];
            const float len = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
            if (len > 0 && (p[0] * c[0] + p[1] * c[1] + p[2] * c[2] + p[3]) / len < -radius)
                return false;
        }
    return true;
}

bool MapCamera::handleKey(uint32_t pressed) {
    constexpr float kTurn = 0.15f;
    if (pressed == 'a')
        yaw -= kTurn;
    else if (pressed == 'd')
        yaw += kTurn;
    else if (pressed == 'w')
        pitch = std::min(1.5f, pitch + kTurn);
    else if (pressed == 's')
        pitch = std::max(-1.5f, pitch - kTurn);
    else if (pressed == '+' || pressed == '=')
        zoom = std::max(0.05f, zoom * 0.8f);
    else if (pressed == '-')
        zoom = std::min(20.0f, zoom * 1.25f);
    else
        return false;
    return true;
}

GpuView MapCamera::view(const gfx::Vec3 &centre, float radius, float scene) const {
    GpuView v;
    const float dist = radius * 2.8f * zoom;
    const float cp = maths::cos(pitch);
    const gfx::Vec3 back{cp * maths::cos(yaw), cp * maths::sin(yaw), maths::sin(pitch)};
    v.eye = {centre[0] + back[0] * dist, centre[1] + back[1] * dist, centre[2] + back[2] * dist};
    v.centre = centre;
    v.radius = radius;
    v.fovY = 0.8f;
    const float zFar = dist + 2 * scene + radius;
    const gfx::Mat4 proj = gfx::perspective(v.fovY, float(v.width) / float(v.height), zFar / 20000, zFar);
    v.viewProj = gfx::multiply(proj, gfx::lookAlong(v.eye, {-back[0], -back[1], -back[2]}, {0, 0, 1}));
    v.screenSize = shadowScreenSize(radius, dist, v.fovY, v.height);
    return v;
}

} // namespace reluva::stlegacy
