// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/render/mesh_render.h"

#include "engines/unreal/formats/actors.h"
#include "engines/unreal/formats/texture.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace reluva::unreal {

namespace {

Vec3f sub(const Vec3f &a, const Vec3f &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vec3f cross(const Vec3f &a, const Vec3f &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

gfx::Mat4 translation(const Vec3f &t) {
    gfx::Mat4 m = gfx::identity();
    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
    return m;
}

gfx::Mat4 scaling(const Vec3f &s) {
    gfx::Mat4 m = gfx::identity();
    m[0] = s[0];
    m[5] = s[1];
    m[10] = s[2];
    return m;
}

gfx::Mat4 rotation(const Rotator &r) {
    const std::array<Vec3f, 3> axes = rotationAxes(r);
    gfx::Mat4 m = gfx::identity();
    for (size_t c = 0; c < 3; ++c)
        for (size_t k = 0; k < 3; ++k)
            m[c * 4 + k] = axes[c][k];
    return m;
}

// The surface flags that change how a triangle is drawn.
constexpr uint32_t kDrawFlags = polyflag::kMasked | polyflag::kTranslucent | polyflag::kModulated | polyflag::kUnlit;

} // namespace

const char *meshTurnName(MeshTurn turn) {
    switch (turn) {
    case MeshTurn::kFloatCopy:
        return "turned onto their float copy";
    case MeshTurn::kReverse:
        return "turned the opposite way";
    default:
        return "as stored";
    }
}

namespace {

// A vector already by Scale (Origin taken off, for a point) on through the
// mesh's turn: an imported mesh's as `turn` says, then the quarter turns of
// yaw; another's RotOrigin.
Vec3f turnScaled(const Mesh &mesh, Vec3f s, MeshTurn turn, int yawQuarters) {
    if (mesh.importAxes && turn != MeshTurn::kNone) {
        // The opposite turn is the transpose (the turn's rows as columns).
        const auto &m = *mesh.importAxes;
        const bool t = turn == MeshTurn::kReverse;
        auto at = [&](size_t row, size_t col) { return t ? m[col][row] : m[row][col]; };
        s = {at(0, 0) * s[0] + at(0, 1) * s[1] + at(0, 2) * s[2], at(1, 0) * s[0] + at(1, 1) * s[1] + at(1, 2) * s[2],
             at(2, 0) * s[0] + at(2, 1) * s[1] + at(2, 2) * s[2]};
        // A quarter turn of yaw takes X to Y: (x, y) to (-y, x).
        for (int q = 0; q < (yawQuarters % 4 + 4) % 4; ++q)
            s = {-s[1], s[0], s[2]};
    }
    // (Engine.dll's C3D frame builder reads no RotOrigin, 0x1032b5a0.)
    if (mesh.importAxes)
        return s;
    const std::array<Vec3f, 3> axes = rotationAxes(mesh.rotOrigin);
    Vec3f p{};
    for (size_t k = 0; k < 3; ++k)
        p[k] = axes[0][k] * s[0] + axes[1][k] * s[1] + axes[2][k] * s[2];
    return p;
}

} // namespace

Vec3f placeMeshVertex(const Mesh &mesh, const Vec3f &v, MeshTurn turn, int yawQuarters) {
    return turnScaled(mesh,
                      {(v[0] - mesh.origin[0]) * mesh.scale[0], (v[1] - mesh.origin[1]) * mesh.scale[1],
                       (v[2] - mesh.origin[2]) * mesh.scale[2]},
                      turn, yawQuarters);
}

Vec3f placeMeshScaled(const Mesh &mesh, const Vec3f &v, MeshTurn turn, int yawQuarters) {
    return turnScaled(mesh, v, turn, yawQuarters);
}

Error buildMeshTopology(const Mesh &mesh, MeshTopology &out) {
    out = MeshTopology{};
    // Each (vertex, texture coordinates) pair once; triangles by texture and flags.
    std::map<std::tuple<int32_t, float, float>, uint32_t> cornerOf;
    std::map<std::pair<int32_t, uint32_t>, std::vector<uint32_t>> groups;
    for (const MeshTri &t : mesh.tris) {
        if (t.polyFlags & polyflag::kInvisible)
            continue;
        auto &list = groups[{t.textureIndex, t.polyFlags & kDrawFlags}];
        for (size_t k = 0; k < 3; ++k) {
            const auto key = std::make_tuple(t.vertex[k], t.uv[k][0], t.uv[k][1]);
            auto it = cornerOf.find(key);
            if (it == cornerOf.end()) {
                it = cornerOf.emplace(key, uint32_t(out.corners.size())).first;
                out.corners.push_back({t.vertex[k], t.uv[k]});
            }
            list.push_back(it->second);
        }
    }
    for (const auto &[key, list] : groups) {
        GpuMesh::Batch b;
        b.textureIndex = key.first;
        b.polyFlags = key.second;
        b.firstIndex = uint32_t(out.indices.size());
        b.indexCount = uint32_t(list.size());
        out.indices.insert(out.indices.end(), list.begin(), list.end());
        out.batches.push_back(b);
    }
    if (out.indices.empty())
        return Error::fail("the mesh has no visible triangles");
    return Error::success();
}

Error uploadMesh(gfx::Renderer3D &renderer, const Mesh &mesh, GpuMesh &out, MeshTurn turn, int yawQuarters) {
    MeshTopology topology;
    if (Error err = buildMeshTopology(mesh, topology))
        return err;
    std::vector<const Vec3f *> frames;
    for (int32_t f = 0; f < mesh.animFrames; ++f)
        frames.push_back(mesh.verts.data() + size_t(f) * size_t(mesh.frameVerts));
    return uploadMesh(renderer, mesh, topology, frames, out, turn, yawQuarters);
}

Error uploadMesh(gfx::Renderer3D &renderer, const Mesh &mesh, const MeshTopology &topology,
                 const std::vector<const Vec3f *> &frames, GpuMesh &out, MeshTurn turn, int yawQuarters,
                 gfx::MeshId reuse) {
    out = GpuMesh{};
    // The mesh's own placement: less Origin, scaled by Scale, turned by RotOrigin.
    auto place = [&](const Vec3f &v) { return placeMeshVertex(mesh, v, turn, yawQuarters); };
    const auto &corners = topology.corners;
    const auto &indices = topology.indices;
    out.batches = topology.batches;
    out.frameVertices = int32_t(corners.size());
    out.frames = int32_t(frames.size());
    std::vector<gfx::Vertex> vertices;
    vertices.reserve(size_t(out.frameVertices) * size_t(out.frames));
    std::vector<Vec3f> positions(size_t(mesh.frameVerts));
    std::vector<Vec3f> normals(size_t(mesh.frameVerts));
    // As Render.dll's DrawMesh and DrawLodMesh: each vertex's normal is the
    // sum of its triangles' normals, each made one long first (so the
    // triangles count alike, not by size), from the winding alone,
    // (p1 - p0) x (p2 - p0) in the mesh's placed space. No turn of the
    // import changes which way that points (they're all proper turns).
    for (const Vec3f *frame : frames) {
        for (size_t v = 0; v < positions.size(); ++v)
            positions[v] = place(frame[v]);
        std::fill(normals.begin(), normals.end(), Vec3f{});
        for (const MeshTri &t : mesh.tris) {
            const Vec3f &a = positions[size_t(t.vertex[0])];
            Vec3f n = cross(sub(positions[size_t(t.vertex[1])], a), sub(positions[size_t(t.vertex[2])], a));
            const float inv = 1 / std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2] + 0.001f);
            for (size_t k = 0; k < 3; ++k)
                n[k] *= inv;
            for (int32_t v : t.vertex)
                for (size_t k = 0; k < 3; ++k)
                    normals[size_t(v)][k] += n[k];
        }
        for (const auto &[vertex, uv] : corners) {
            gfx::Vertex gv{};
            const Vec3f &p = positions[size_t(vertex)];
            std::copy(p.begin(), p.end(), gv.pos);
            gv.uv[0] = uv[0];
            gv.uv[1] = uv[1];
            const Vec3f &n = normals[size_t(vertex)];
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (size_t k = 0; k < 3; ++k)
                gv.normal[k] = len > 0 ? n[k] / len : 0;
            gv.color[0] = gv.color[1] = gv.color[2] = gv.color[3] = 255;
            vertices.push_back(gv);
        }
        if (frame == frames.front()) {
            Vec3f lo{1e30f, 1e30f, 1e30f};
            Vec3f hi{-1e30f, -1e30f, -1e30f};
            for (const Vec3f &p : positions)
                for (size_t k = 0; k < 3; ++k) {
                    lo[k] = std::min(lo[k], p[k]);
                    hi[k] = std::max(hi[k], p[k]);
                }
            for (size_t k = 0; k < 3; ++k)
                out.center[k] = (lo[k] + hi[k]) / 2;
            const Vec3f half = sub(hi, out.center);
            out.radius = std::max(1.0f, std::sqrt(half[0] * half[0] + half[1] * half[1] + half[2] * half[2]));
        }
    }
    if (reuse) {
        if (!renderer.setMeshVertices(reuse, vertices)) {
            out.mesh = reuse;
            return Error::success();
        }
        renderer.destroyMesh(reuse);
    }
    return renderer.createMesh(vertices, indices, out.mesh);
}

gfx::Mat4 meshPlacement(const Vec3f &location, const Rotator &rot, float drawScale, const Vec3f &prePivot,
                        const Rotator &preRotate) {
    const gfx::Mat4 flip = scaling({1, -1, 1});
    gfx::Mat4 m = gfx::multiply(
        flip, translation({location[0] + prePivot[0], location[1] + prePivot[1], location[2] + prePivot[2]}));
    m = gfx::multiply(m, rotation(rot));
    m = gfx::multiply(m, rotation(preRotate));
    return gfx::multiply(m, scaling({drawScale, drawScale, drawScale}));
}

// RotOrigin's turn R (its rows where each axis goes), then
// R diag(scale) R^T: scaled along the axes before it, turned back. An
// imported mesh has no RotOrigin: along the axes as they are.
gfx::Mat4 meshAxisScaling(const Mesh &mesh, const Vec3f &scale) {
    const std::array<Vec3f, 3> axes = rotationAxes(mesh.importAxes ? Rotator{} : mesh.rotOrigin);
    gfx::Mat4 m = scaling({1, 1, 1});
    for (size_t col = 0; col < 3; ++col)
        for (size_t row = 0; row < 3; ++row) {
            float v = 0;
            for (size_t k = 0; k < 3; ++k)
                v += axes[k][row] * scale[k] * axes[k][col];
            m[col * 4 + row] = v;
        }
    return m;
}

MeshPose poseAt(const Mesh &mesh, const MeshAnimSeq *anim, float time, float startFraction) {
    MeshPose p;
    if (!anim || anim->numFrames <= 0 || mesh.animFrames <= 0)
        return p;
    const float n = float(anim->numFrames);
    float t = startFraction * n;
    if (anim->rate > 0)
        t += time * anim->rate;
    const float whole = std::floor(t);
    const int32_t f = int32_t(whole) % anim->numFrames;
    p.frame = anim->startFrame + f;
    p.next = anim->rate > 0 ? anim->startFrame + (f + 1) % anim->numFrames : p.frame;
    p.lerp = anim->rate > 0 ? t - whole : 0;
    return p;
}

MeshPose poseAtFraction(const Mesh &mesh, const MeshAnimSeq *anim, float fraction, bool loop) {
    MeshPose p;
    if (!anim || anim->numFrames <= 0 || mesh.animFrames <= 0)
        return p;
    const float t = std::max(0.0f, fraction) * float(anim->numFrames);
    const float whole = std::floor(t);
    const int32_t f = std::min(int32_t(whole), anim->numFrames - 1);
    p.frame = anim->startFrame + f;
    p.next = f + 1 < anim->numFrames ? p.frame + 1 : loop ? anim->startFrame : p.frame;
    p.lerp = p.next == p.frame ? 0 : t - whole;
    return p;
}

Error MeshFrames::open(const Mesh &mesh) {
    if (mesh.animFrames <= 0)
        return Error::fail("the mesh has no frames");
    return buildMeshTopology(mesh, _topology);
}

Error MeshFrames::at(gfx::Renderer3D &renderer, Mesh &mesh, MeshPose &pose, std::vector<GpuMesh> &spent, GpuMesh &out,
                     MeshTurn turn, int yawQuarters) {
    const int32_t last = std::max(0, mesh.animFrames - 1);
    const int32_t frame = std::clamp(pose.frame, 0, last);
    const int32_t next = std::clamp(pose.next, 0, last);
    const int32_t first = frame / kLot * kLot;
    const int32_t end = std::min(first + kLot, last);
    if (next < first || next > end) {
        if (Error err =
                uploadMesh(renderer, mesh, _topology, {mesh.frame(frame), mesh.frame(next)}, out, turn, yawQuarters))
            return err;
        spent.push_back(out);
        pose.frame = 0;
        pose.next = 1;
        return Error::success();
    }
    GpuMesh &lot = _lots[first / kLot];
    if (lot.frames < end - first + 1) {
        if (lot.mesh)
            spent.push_back(lot); // short, from before the mesh got more frames: this frame may have drawn it
        lot = {};
        std::vector<const Vec3f *> frames;
        for (int32_t f = first; f <= end; ++f)
            frames.push_back(mesh.frame(f));
        if (Error err = uploadMesh(renderer, mesh, _topology, frames, lot, turn, yawQuarters)) {
            lot = {};
            return err;
        }
    }
    out = lot;
    pose.frame = frame - first;
    pose.next = next - first;
    return Error::success();
}

Error MeshFrames::posed(gfx::Renderer3D &renderer, const Mesh &mesh, const Vec3f *vertices, GpuMesh &out, MeshTurn turn,
                        int yawQuarters) {
    if (_posedUsed == _posed.size())
        _posed.push_back(0);
    gfx::MeshId &kept = _posed[_posedUsed];
    const Error err = uploadMesh(renderer, mesh, _topology, {vertices}, out, turn, yawQuarters, kept);
    kept = out.mesh;
    _posedUsed += !err;
    return err;
}

void MeshFrames::clear(gfx::Renderer3D &renderer) {
    for (const gfx::MeshId id : _posed)
        if (id)
            renderer.destroyMesh(id);
    _posed.clear();
    _posedUsed = 0;
    for (const auto &[first, lot] : _lots)
        if (lot.mesh)
            renderer.destroyMesh(lot.mesh);
    _lots.clear();
}

void drawMesh(gfx::Renderer3D &renderer, const GpuMesh &mesh, const gfx::Mat4 &placement, const MeshPose &pose,
              const std::vector<gfx::TextureId> &textures, const MeshLight &light, float exposure, uint8_t style,
              const MeshFog *fog, const MeshPass *pass) {
    for (const GpuMesh::Batch &batch : mesh.batches) {
        GpuMesh::Batch b = batch;
        if (style == kStyleTranslucent)
            b.polyFlags |= polyflag::kTranslucent;
        else if (style == kStyleModulated)
            b.polyFlags |= polyflag::kModulated;
        else if (style == kStyleMasked)
            b.polyFlags |= polyflag::kMasked;
        gfx::DrawCall call;
        call.mesh = mesh.mesh;
        call.firstIndex = b.firstIndex;
        call.indexCount = b.indexCount;
        call.model = placement;
        // Between two frames: the later's vertices, blended back towards the earlier's.
        call.vertexOffset = pose.next * mesh.frameVertices;
        call.oldVertexOffset = pose.frame * mesh.frameVertices;
        call.backLerp = pose.next == pose.frame ? 0 : 1 - pose.lerp;
        call.texture =
            b.textureIndex >= 0 && size_t(b.textureIndex) < textures.size() ? textures[size_t(b.textureIndex)] : 0;
        call.state.cull = gfx::Cull::kNone;
        call.color = {exposure, exposure, exposure, 1};
        if (b.polyFlags & polyflag::kUnlit) {
            call.rgbSource = gfx::ColorSource::kConstant;
        } else {
            call.rgbSource = gfx::ColorSource::kLighting;
            call.ambientLight = light.ambient;
            call.directedLight = light.directed;
            call.lightDirection = light.direction;
            if (light.perVertex) {
                call.vertexLightCount = int(std::min<size_t>(light.lights.size(), gfx::kMaxVertexLights));
                for (int i = 0; i < call.vertexLightCount; ++i)
                    call.vertexLights[size_t(i)] = light.lights[size_t(i)];
                call.vertexLightScale = light.scale;
                call.specular = light.specular;
            }
        }
        if (pass) {
            if (pass->texture)
                call.texture = pass->texture;
            if (pass->envMap)
                call.texGen = gfx::TexGen::kEnvironment;
            if (pass->fatness != 0) {
                call.deforms[0].type = gfx::Deform::Type::kWave;
                call.deforms[0].wave.base = pass->fatness;
            }
            if (pass->unlit) {
                const float g = std::clamp(pass->glow, 0.0f, 1.0f) * exposure;
                call.rgbSource = gfx::ColorSource::kConstant;
                call.vertexLightCount = 0;
                call.color = {g * pass->unlitColor[0], g * pass->unlitColor[1], g * pass->unlitColor[2], 1};
            } else if (style != kStyleBlended && pass->glow < 1) {
                // Render.dll: the first pass at least a hundredth, the
                // second by its glow as it is.
                for (size_t k = 0; k < 3; ++k)
                    call.color[k] *= pass->second ? std::max(pass->glow, 0.0f) : std::max(pass->glow, 0.01f);
            }
        }
        if (b.polyFlags & polyflag::kMasked)
            call.state.alphaTest = gfx::AlphaTest::kGe128;
        if (style == kStyleBlended) {
            call.state.src = gfx::Blend::kSrcAlpha;
            call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
            call.state.depthWrite = false;
            call.color[3] = std::clamp(pass ? pass->glow : 1.0f, 0.0f, 1.0f);
            // The drivers' blended polygon (D3DDrv's and OpenGLDrv's
            // DrawGouraudPolygon) takes the blend ratio as its alpha and
            // scales its colour by it too: a pass fades in as glow².
            if (pass)
                for (size_t k = 0; k < 3; ++k)
                    call.color[k] *= call.color[3];
        } else if (style == kStyleSubtractive) {
            call.state.src = gfx::Blend::kZero;
            call.state.dst = gfx::Blend::kSrcColor;
            call.state.depthWrite = false;
        } else if (b.polyFlags & polyflag::kTranslucent) {
            call.state.src = gfx::Blend::kOne;
            call.state.dst = gfx::Blend::kOneMinusSrcColor;
            call.state.depthWrite = false;
        } else if (b.polyFlags & polyflag::kModulated) {
            call.state.src = gfx::Blend::kDstColor;
            call.state.dst = gfx::Blend::kSrcColor;
            call.state.depthWrite = false;
            call.rgbSource = gfx::ColorSource::kConstant;
            call.color = {1, 1, 1, 1};
        }
        renderer.draw(call);
        if (fog && !(b.polyFlags & (polyflag::kTranslucent | polyflag::kModulated)) && style != kStyleBlended &&
            style != kStyleSubtractive) {
            if (fog->volumes)
                drawVolumeOver(renderer, call);
            if (fog->distance > 0)
                drawFogOver(renderer, call, *fog);
        }
    }
}

void drawMeshShadow(gfx::Renderer3D &renderer, const GpuMesh &mesh, const gfx::Mat4 &placement, const MeshPose &pose,
                    const ShadowShade &shade) {
    for (const GpuMesh::Batch &b : mesh.batches) {
        if (b.polyFlags & (polyflag::kTranslucent | polyflag::kModulated))
            continue;
        gfx::DrawCall call;
        call.mesh = mesh.mesh;
        call.firstIndex = b.firstIndex;
        call.indexCount = b.indexCount;
        call.model = placement;
        call.vertexOffset = pose.next * mesh.frameVertices;
        call.oldVertexOffset = pose.frame * mesh.frameVertices;
        call.backLerp = pose.next == pose.frame ? 0 : 1 - pose.lerp;
        call.texture = 0;
        call.rgbSource = gfx::ColorSource::kShadow;
        call.alphaSource = gfx::ColorSource::kConstant;
        call.shadowLight = shade.light;
        call.shadowReach = shade.reach;
        call.shadowStrength = shade.strength;
        call.shadowMax = shade.most;
        call.state.cull = gfx::Cull::kNone;
        call.state.src = gfx::Blend::kZero;
        call.state.dst = gfx::Blend::kSrcColor;
        call.state.depthWrite = false;
        renderer.draw(call);
    }
}

gfx::Mat4 planarShadow(const gfx::Vec3 &light, const gfx::Vec3 &n, float d) {
    // M = (P.L) I - L P^T, with the plane P = (n, -d) and L = (light, 1).
    const std::array<float, 4> P{n[0], n[1], n[2], -d};
    const std::array<float, 4> L{light[0], light[1], light[2], 1};
    const float dot = P[0] * L[0] + P[1] * L[1] + P[2] * L[2] + P[3] * L[3];
    gfx::Mat4 m{};
    for (size_t col = 0; col < 4; ++col)
        for (size_t row = 0; row < 4; ++row)
            m[col * 4 + row] = (row == col ? dot : 0) - L[row] * P[col];
    return m;
}

void drawFogOver(gfx::Renderer3D &renderer, const gfx::DrawCall &drawn, const MeshFog &fog) {
    gfx::DrawCall f = drawn;
    f.texture = 0;
    f.texGen = gfx::TexGen::kUv;
    f.rgbSource = f.alphaSource = gfx::ColorSource::kConstant;
    f.color = {fog.color[0], fog.color[1], fog.color[2], 1};
    f.fogDistance = fog.distance;
    f.dynamicLights = f.dynamicLightsTextured = false;
    f.state.src = gfx::Blend::kSrcAlpha;
    f.state.dst = gfx::Blend::kOneMinusSrcAlpha;
    f.state.depthEqual = true;
    f.state.depthWrite = false;
    f.state.alphaTest = gfx::AlphaTest::kNone;
    renderer.draw(f);
}

void drawVolumeOver(gfx::Renderer3D &renderer, const gfx::DrawCall &drawn) {
    gfx::DrawCall v = drawn;
    v.volumeLights = true;
    v.dynamicLights = v.dynamicLightsTextured = false;
    v.state.src = gfx::Blend::kOne;
    v.state.dst = gfx::Blend::kOneMinusSrcAlpha;
    v.state.depthEqual = true;
    v.state.depthWrite = false;
    v.state.alphaTest = gfx::AlphaTest::kNone;
    renderer.draw(v);
}

} // namespace reluva::unreal
