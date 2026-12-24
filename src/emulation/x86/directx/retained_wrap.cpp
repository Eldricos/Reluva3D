// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Wraps: texture coordinates worked out from where each vertex is.

#include "common/maths.h"
#include "emulation/x86/directx/retained.h"

#include <cmath>
#include <numbers>

namespace reluva::x86::rm {

namespace {

// D3DRMWRAPTYPE.
enum : uint32_t { kWrapFlat = 0, kWrapCylinder = 1, kWrapSphere = 2, kWrapChrome = 3 };

} // namespace

const ComInterface *Wrap::query(const std::string &iid) {
    return iid == s->interfaces.wrap.iid || iid == kIidObject ? &s->interfaces.wrap : nullptr;
}

uint32_t Wrap::init(Cpu &c) {
    if (c.arg(1) > kWrapChrome)
        return kRmErrBadValue;
    type = c.arg(1);
    reference = s->com.shared<Frame>(c.arg(2));
    auto vectorAt = [&](int i) { return Vector{asFloat(c.arg(i)), asFloat(c.arg(i + 1)), asFloat(c.arg(i + 2))}; };
    origin = vectorAt(3);
    direction = vectorAt(6);
    up = vectorAt(9);
    textureOrigin = {asFloat(c.arg(12)), asFloat(c.arg(13))};
    textureScale = {asFloat(c.arg(14)), asFloat(c.arg(15))};
    return kRmOk;
}

std::array<float, 2> Wrap::coordinates(const Vector &position, const Vector &normal) const {
    const Matrix axes = basis(direction, up);
    auto inAxes = [&](const Vector &v) {
        return Vector{dot(v, {axes[0], axes[1], axes[2]}), dot(v, {axes[4], axes[5], axes[6]}),
                      dot(v, {axes[8], axes[9], axes[10]})};
    };
    Vector p = inAxes({position[0] - origin[0], position[1] - origin[1], position[2] - origin[2]});
    if (type == kWrapChrome) {
        // What's seen from the origin in the surface, on a sphere so far
        // off that only the way there matters.
        const Vector n = inAxes(normal);
        const float twice = 2 * dot(p, n);
        p = {p[0] - twice * n[0], p[1] - twice * n[1], p[2] - twice * n[2]};
    }
    const auto [x, y, z] = p;
    constexpr float kPi = std::numbers::pi_v<float>;
    float u = x;
    float v = y;
    if (type != kWrapFlat) {
        u = maths::atan2(x, y) / (2 * kPi);
        v = z;
        if (type != kWrapCylinder) {
            const float length = std::sqrt(x * x + y * y + z * z);
            v = length > 0 ? maths::atan(z / length) / kPi : 0;
        }
    }
    return {u * textureScale[0] - textureOrigin[0], v * textureScale[1] - textureOrigin[1]};
}

uint32_t Wrap::apply(RmObject *object, const Matrix &toReference) const {
    const Matrix back = inverse(toReference);
    auto set = [&](Mesh::Vertex &vertex, const Vector &n) {
        Vector turned{};
        for (size_t k = 0; k < 3; ++k)
            turned[k] = n[0] * back[k * 4] + n[1] * back[k * 4 + 1] + n[2] * back[k * 4 + 2];
        const auto [u, v] = coordinates(transformPoint(vertex.position, toReference), normalized(turned));
        vertex.u = u;
        vertex.v = v;
    };
    auto setFace = [&](Face &face) {
        for (size_t i = 0; i < face.corners.size(); ++i)
            set(face.geometry->vertices[face.corners[i].vertex], face.normalAt(i));
        face.geometry->version++;
    };
    if (auto *mesh = dynamic_cast<Mesh *>(object)) {
        for (Mesh::Group &g : mesh->groups)
            for (Mesh::Vertex &v : g.vertices)
                set(v, v.normal);
    } else if (auto *builder = dynamic_cast<MeshBuilder *>(object)) {
        for (Mesh::Vertex &v : builder->geometry->vertices) // those in no face too
            set(v, {});
        for (const auto &face : builder->faces)
            setFace(*face);
    } else if (auto *face = dynamic_cast<Face *>(object)) {
        setFace(*face);
    } else {
        return kRmErrBadObject;
    }
    return kRmOk;
}

std::optional<uint32_t> Wrap::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "Init")
        return init(c);
    if (m == "Apply")
        return apply(s->com.as<RmObject>(c.arg(1)), identity());
    if (m == "ApplyRelative") { // (the object's frame, object)
        const Frame *frame = s->com.as<Frame>(c.arg(1));
        const Matrix world = frame ? frame->world() : identity();
        return apply(s->com.as<RmObject>(c.arg(2)), reference ? multiply(world, inverse(reference->world())) : world);
    }
    return std::nullopt;
}

} // namespace reluva::x86::rm
