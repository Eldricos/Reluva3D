// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The visuals that aren't meshes: shadows, the program's own (user
// visuals), and progressive meshes, which hold nothing to draw.

#include "common/log.h"
#include "emulation/x86/directx/retained.h"

#include <algorithm>

namespace reluva::x86::rm {

const ComInterface *Shadow::query(const std::string &iid) {
    return iid == s->interfaces.shadow.iid || iid == kIidVisual || iid == kIidObject ? &s->interfaces.shadow : nullptr;
}

uint32_t Shadow::init(Cpu &c) {
    visual = s->com.shared<RmObject>(c.arg(1));
    light = s->com.shared<Light>(c.arg(2));
    point = {asFloat(c.arg(3)), asFloat(c.arg(4)), asFloat(c.arg(5))};
    normal = normalized({asFloat(c.arg(6)), asFloat(c.arg(7)), asFloat(c.arg(8))});
    return visual && light ? kRmOk : kRmErrBadObject;
}

std::optional<uint32_t> Shadow::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "Init")
        return init(c);
    return std::nullopt;
}

void Shadow::cast(const Mesh &mesh, const Matrix &world, const Vector &from, bool directional,
                  Mesh::Group &onto) const {
    auto height = [this](const Vector &p) { return dot({p[0] - point[0], p[1] - point[1], p[2] - point[2]}, normal); };
    // Seen from the light's side of the plane, whichever way its normal points.
    const float lightHeight = directional ? -dot(from, normal) : height(from);
    const float side = lightHeight < 0 ? -1.0f : 1.0f;
    if (lightHeight == 0)
        return;
    for (const Mesh::Group &g : mesh.groups) {
        const auto base = uint32_t(onto.vertices.size());
        std::vector<bool> casts;
        for (const Mesh::Vertex &v : g.vertices) {
            Mesh::Vertex on;
            const Vector p = transformPoint(v.position, world);
            const float h = height(p);
            // What's behind the plane, or level with the light or beyond it, casts nothing on it.
            const bool between =
                h * side >= 0 && (directional || (lightHeight - h) * side > 1e-4f * side * lightHeight);
            casts.push_back(between);
            if (between) {
                const float t = directional ? h / lightHeight : h / (lightHeight - h);
                for (size_t k = 0; k < 3; ++k)
                    on.position[k] = p[k] + t * (directional ? from[k] : p[k] - from[k]);
            }
            onto.vertices.push_back(on);
        }
        for (const auto &face : g.faces) {
            if (!std::all_of(face.begin(), face.end(), [&](uint32_t i) { return i < casts.size() && casts[i]; }))
                continue;
            auto &made = onto.faces.emplace_back(face);
            for (uint32_t &i : made)
                i += base;
        }
    }
}

const ComInterface *UserVisual::query(const std::string &iid) {
    return iid == s->interfaces.userVisual.iid || iid == kIidVisual || iid == kIidObject ? &s->interfaces.userVisual
                                                                                         : nullptr;
}

std::optional<uint32_t> UserVisual::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m != "Init") // (function, argument)
        return std::nullopt;
    function = c.arg(1);
    argument = c.arg(2);
    return kRmOk;
}

const ComInterface *ProgressiveMesh::query(const std::string &iid) {
    return iid == s->interfaces.progressiveMesh.iid || iid == kIidVisual || iid == kIidObject
               ? &s->interfaces.progressiveMesh
               : nullptr;
}

std::optional<uint32_t> ProgressiveMesh::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m == "Load") {
        log::warning("Direct3DRM: a progressive mesh's data isn't read: no documentation gives its layout");
        result = kRmErrBadPmData;
        for (const uint32_t event : events) // "Events will also be signaled if an error occurs"
            s->process.setEvent(event);
        return result;
    }
    if (m == "GetLoadStatus") { // a D3DRMPMESHLOADSTATUS: 32 bytes, its size, five counts, the result, flags
        if (!c.valid(c.arg(1), 32))
            return kRmErrBadValue;
        c.write32(c.arg(1), 32);
        for (uint32_t at = 4; at < 32; at += 4)
            c.write32(c.arg(1) + at, at == 24 ? result : 0);
        return kRmOk;
    }
    if (m == "RegisterEvents") { // (event, flags, 0)
        events.push_back(c.arg(1));
        return kRmOk;
    }
    if (m == "Abort")
        return kRmOk;
    if (m == "SetQuality") {
        quality = c.arg(1);
        return kRmOk;
    }
    if (m == "GetQuality") {
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        c.write32(c.arg(1), quality);
        return kRmOk;
    }
    if (m == "CreateMesh" || m == "Duplicate" || m == "GetBox")
        return kRmErrNotEnoughData;
    return kRmErrPending; // the rest, all of its detail
}

} // namespace reluva::x86::rm
