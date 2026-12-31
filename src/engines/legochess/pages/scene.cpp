// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/legochess/pages/scene.h"

#include "common/maths.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>

namespace reluva::legochess {

namespace {

gfx::Vec3 cross(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

gfx::Vec3 minus(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

gfx::Vec3 unit(const gfx::Vec3 &v) {
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return length > 0 ? gfx::Vec3{v[0] / length, v[1] / length, v[2] / length} : gfx::Vec3{0, 0, 1};
}

} // namespace

gfx::Mat4 toRenderer() {
    gfx::Mat4 m = gfx::identity();
    m[5] = -1;
    m[10] = -1;
    return m;
}

void Scene::release(Part &part) {
    for (const Group &group : part.groups)
        _renderer.destroyMesh(group.mesh);
    part.groups.clear();
    part.stale = true;
}

void Scene::clear() {
    for (Placed &placed : _models)
        for (Part &part : placed.parts)
            release(part);
    _models.clear();
    for (const auto &[key, id] : _textures)
        if (id)
            _renderer.destroyTexture(id);
    _textures.clear();
    _missing.clear();
}

Error Scene::add(const std::string &path) {
    Placed placed;
    if (Error e = _data.readModel(path, placed.model))
        return e;
    placed.folder = folderOf(path);
    placed.looks = placed.model.map.faces;
    placed.parts.resize(placed.model.mesh.parts.size());
    _models.push_back(std::move(placed));
    pose(_models.size() - 1, _models.back().model.mesh.nodes);
    return {};
}

void Scene::pose(size_t index, const std::vector<Node> &nodes) {
    Placed &placed = _models[index];
    std::vector<gfx::Mat4> places;
    if (placeParts(nodes, placed.parts.size(), places))
        return;
    for (size_t i = 0; i < places.size(); i++)
        placed.parts[i].place = gfx::multiply(toRenderer(), places[i]);
}

void Scene::change(size_t index, const std::vector<SurfaceChange> &changes) {
    Placed &placed = _models[index];
    for (const SurfaceChange &c : changes) {
        if (c.part >= placed.parts.size() || c.face >= placed.model.mesh.parts[c.part].faceCount)
            continue;
        placed.looks[placed.model.mesh.parts[c.part].firstFace + c.face] = c.surface;
        placed.parts[c.part].stale = true;
    }
}

void Scene::restore(size_t index) {
    Placed &placed = _models[index];
    placed.looks = placed.model.map.faces;
    for (Part &part : placed.parts)
        part.stale = true;
}

gfx::TextureId Scene::texture(const std::string &folder, uint32_t number, uint32_t flags) {
    if (number == FaceSurface::kNoTexture || (flags & FaceSurface::kUntextured))
        return 0;
    flags &= FaceSurface::kColorKey | FaceSurface::kBlended;
    const auto [found, isNew] = _textures.emplace(std::pair{folder, std::array{number, flags}}, 0);
    if (!isNew)
        return found->second;
    size_t page = 0;
    const TextureList *list = _data.findTexture(folder, number, page);
    image::Image picture;
    Error e = list ? _data.readPage(folder, *list, page, flags, picture) : Error::fail("in none of the folder's lists");
    if (!e)
        e = _renderer.createTexture(picture.w, picture.h, picture.rgba.data(), {}, found->second);
    if (e)
        _missing.push_back("texture " + std::to_string(number) + ": " + e.message);
    return found->second;
}

void Scene::upload(Placed &placed, size_t index) {
    Part &part = placed.parts[index];
    release(part);
    part.stale = false;
    const Mesh &mesh = placed.model.mesh;
    const Mesh::Part &shape = mesh.parts[index];
    std::vector<gfx::Vec3> flat(shape.faceCount);
    std::vector<std::vector<uint32_t>> facesAt(shape.vertexCount); // by vertex
    for (uint32_t f = 0; f < shape.faceCount; f++) {
        const Mesh::Face &face = mesh.faces[shape.firstFace + f];
        const auto corner = [&](size_t c) { return mesh.vertices[shape.firstVertex + face.vertices[c]]; };
        flat[f] = unit(cross(minus(corner(2), corner(0)), minus(corner(1), corner(0))));
        for (const uint32_t v : face.vertices)
            facesAt[v].push_back(f);
    }

    std::map<std::array<uint32_t, 2>, std::vector<gfx::Vertex>> byLook; // by texture and flags
    for (uint32_t f = 0; f < shape.faceCount; f++) {
        const Mesh::Face &face = mesh.faces[shape.firstFace + f];
        const FaceSurface &look = placed.looks[shape.firstFace + f];
        std::vector<gfx::Vertex> &out = byLook[{look.texture, look.flags}];
        for (size_t c = 0; c < 3; c++) {
            gfx::Vec3 normal = flat[f];
            if (face.smoothing)
                for (const uint32_t other : facesAt[face.vertices[c]])
                    if (other != f && (mesh.faces[shape.firstFace + other].smoothing & face.smoothing))
                        for (size_t k = 0; k < 3; k++)
                            normal[k] += flat[other][k];
            normal = unit(normal);
            const gfx::Vec3 &at = mesh.vertices[shape.firstVertex + face.vertices[c]];
            gfx::Vertex vertex{};
            std::copy(at.begin(), at.end(), vertex.pos);
            std::copy(normal.begin(), normal.end(), vertex.normal);
            std::copy(look.uv[c].begin(), look.uv[c].end(), vertex.uv);
            std::fill_n(vertex.color, 4, uint8_t(255));
            out.push_back(vertex);
        }
    }
    for (const auto &[look, vertices] : byLook) {
        std::vector<uint32_t> indices(vertices.size());
        for (uint32_t i = 0; i < indices.size(); i++)
            indices[i] = i;
        Group group = {0, uint32_t(indices.size()), look[0], look[1]};
        if (!_renderer.createMesh(vertices, indices, group.mesh))
            part.groups.push_back(group);
    }
}

bool Scene::bounds(gfx::Vec3 &lo, gfx::Vec3 &hi) const {
    lo = {1e30f, 1e30f, 1e30f};
    hi = {-1e30f, -1e30f, -1e30f};
    for (const Placed &placed : _models)
        for (size_t i = 0; i < placed.parts.size(); i++) {
            const Mesh::Part &shape = placed.model.mesh.parts[i];
            for (uint32_t v = 0; v < shape.vertexCount; v++) {
                const gfx::Vec3 p =
                    gfx::transformPoint(placed.parts[i].place, placed.model.mesh.vertices[shape.firstVertex + v]);
                for (size_t k = 0; k < 3; k++) {
                    lo[k] = std::min(lo[k], p[k]);
                    hi[k] = std::max(hi[k], p[k]);
                }
            }
        }
    return lo[0] <= hi[0];
}

size_t Scene::triangles() const {
    size_t count = 0;
    for (const Placed &placed : _models)
        count += placed.model.mesh.faces.size();
    return count;
}

void Scene::draw(const gfx::Vec3 &eye) {
    std::vector<std::pair<float, gfx::DrawCall>> later; // by distance
    for (Placed &placed : _models)
        for (size_t i = 0; i < placed.parts.size(); i++) {
            Part &part = placed.parts[i];
            if (part.stale)
                upload(placed, i);
            for (const Group &group : part.groups) {
                gfx::DrawCall call;
                call.mesh = group.mesh;
                call.indexCount = group.indices;
                call.model = part.place;
                call.texture = texture(placed.folder, group.texture, group.flags);
                if (const uint32_t material = group.flags & FaceSurface::kMaterialMask;
                    (group.flags & FaceSurface::kMaterial) && material < placed.model.map.materials.size()) {
                    const gfx::Vec3 &color = placed.model.map.materials[material];
                    call.color = {color[0], color[1], color[2], 1};
                }
                call.rgbSource = gfx::ColorSource::kLighting;
                call.ambientLight = {0.6f, 0.6f, 0.6f};
                call.directedLight = {0.5f, 0.5f, 0.5f};
                call.lightDirection = {0.4f, 0.8f, 0.45f};
                call.state.cull = gfx::Cull::kFront; // wound clockwise, seen from the front (0x44cb47)
                if (group.flags & FaceSurface::kColorKey)
                    call.state.alphaTest = gfx::AlphaTest::kGe128;
                if (group.flags & (FaceSurface::kBlended | FaceSurface::kSorted)) {
                    call.state.src = gfx::Blend::kSrcAlpha;
                    call.state.dst = gfx::Blend::kOneMinusSrcAlpha;
                    call.state.depthWrite = false;
                    const gfx::Vec3 away = minus({part.place[12], part.place[13], part.place[14]}, eye);
                    later.emplace_back(away[0] * away[0] + away[1] * away[1] + away[2] * away[2], call);
                } else {
                    _renderer.draw(call);
                }
            }
        }
    std::stable_sort(later.begin(), later.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (const auto &[distance, call] : later)
        _renderer.draw(call);
}

void Orbit::frame(const gfx::Vec3 &lo, const gfx::Vec3 &hi) {
    *this = {};
    for (size_t k = 0; k < 3; k++)
        center[k] = (lo[k] + hi[k]) / 2;
    const gfx::Vec3 size = minus(hi, lo);
    radius = std::max(0.05f, std::sqrt(size[0] * size[0] + size[1] * size[1] + size[2] * size[2]) / 2);
    distance = radius * 2.6f;
}

bool Orbit::handle(const Event &ev) {
    if (ev.type == EventType::kKeyDown && (ev.key == '+' || ev.key == '=')) {
        distance = std::max(radius * 0.1f, distance * 0.9f);
    } else if (ev.type == EventType::kKeyDown && ev.key == '-') {
        distance /= 0.9f;
    } else if (ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft) {
        dragging = true;
        lastX = ev.mouseX;
        lastY = ev.mouseY;
    } else if (ev.type == EventType::kMouseUp && ev.button == MouseButton::kLeft) {
        dragging = false;
    } else if (ev.type == EventType::kMouseMove && dragging) {
        yaw -= float(ev.mouseX - lastX) * 0.01f;
        pitch = std::clamp(pitch + float(ev.mouseY - lastY) * 0.01f, -1.5f, 1.5f);
        lastX = ev.mouseX;
        lastY = ev.mouseY;
    } else if (ev.type == EventType::kMouseWheel) {
        distance = std::max(radius * 0.1f, distance * maths::pow(0.9f, float(ev.wheelY)));
    } else {
        return false;
    }
    return true;
}

gfx::Mat4 Orbit::viewProj(int width, int height, gfx::Vec3 &eye) const {
    const gfx::Vec3 offset{maths::cos(pitch) * maths::sin(yaw), maths::sin(pitch), maths::cos(pitch) * maths::cos(yaw)};
    for (size_t k = 0; k < 3; k++)
        eye[k] = center[k] + offset[k] * distance;
    return gfx::multiply(
        gfx::perspective(0.8f, float(width) / float(height), std::max(0.01f, radius * 0.01f), radius * 60 + distance),
        gfx::lookAlong(eye, {-offset[0], -offset[1], -offset[2]}, {0, 1, 0}));
}

gfx::Mat4 cameraView(const CameraPath::Frame &camera, int width, int height, gfx::Vec3 &eye) {
    constexpr float kHalfHeight = 240; // of the picture the lens is for, 640 x 480
    constexpr float kTurn = 2 * 3.14159265f / 65536;
    eye = gfx::transformPoint(toRenderer(), camera.eye);
    const gfx::Vec3 forward = unit(minus(gfx::transformPoint(toRenderer(), camera.target), eye));
    const float roll = float(camera.roll) * kTurn;
    const gfx::Vec3 side = unit(cross(forward, {0, 1, 0}));
    const gfx::Vec3 above = cross(side, forward);
    gfx::Vec3 up{};
    for (size_t k = 0; k < 3; k++)
        up[k] = above[k] * maths::cos(roll) + side[k] * maths::sin(roll);
    const float fovY = 2 * maths::atan2(kHalfHeight, std::max(camera.lens, 1.0f));
    return gfx::multiply(gfx::perspective(fovY, float(width) / float(height), 1, 100000),
                         gfx::lookAlong(eye, forward, up));
}

} // namespace reluva::legochess
