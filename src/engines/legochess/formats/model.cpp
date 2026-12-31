// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The models: docs/engines/legochess/formats/msh.md and fmp.md.

#include "engines/legochess/formats/model.h"

#include <string>
#include <utility>

namespace reluva::legochess {

Node Node::read(Fields &fields, size_t offset) {
    Node node;
    node.part = fields.u32(offset);
    node.child = fields.u32(offset + 4);
    node.next = fields.u32(offset + 8);
    for (size_t axis = 0; axis < 3; axis++)
        node.axes[axis] = fields.vec3(offset + 12 + axis * 12);
    node.position = fields.vec3(offset + 48);
    return node;
}

gfx::Mat4 Node::matrix() const {
    gfx::Mat4 m = gfx::identity();
    // The game's points are rows, multiplied from the left (0x4571f0): its
    // rows are the columns of a matrix for points as columns.
    for (size_t axis = 0; axis < 3; axis++)
        for (size_t k = 0; k < 3; k++)
            m[axis * 4 + k] = axes[axis][k];
    for (size_t k = 0; k < 3; k++)
        m[12 + k] = position[k];
    return m;
}

Error placeParts(const std::vector<Node> &nodes, size_t parts, std::vector<gfx::Mat4> &out) {
    out.assign(parts, gfx::identity());
    if (nodes.empty())
        return {};
    std::vector<bool> met(nodes.size(), false);
    std::vector<std::pair<uint32_t, gfx::Mat4>> left = {{0, gfx::identity()}};
    while (!left.empty()) {
        const auto [index, parent] = left.back();
        left.pop_back();
        if (index >= nodes.size() || met[index] || nodes[index].part >= parts)
            return Error::fail("a tree of parts that doesn't hold together");
        met[index] = true;
        const Node &node = nodes[index];
        const gfx::Mat4 place = gfx::multiply(parent, node.matrix());
        out[node.part] = place;
        if (node.next != Node::kNone)
            left.emplace_back(node.next, parent);
        if (node.child != Node::kNone)
            left.emplace_back(node.child, place);
    }
    return {};
}

Error Mesh::parse(const std::vector<uint8_t> &data) {
    constexpr size_t kHeader = 72;
    constexpr size_t kPart = 36;
    *this = {};
    Fields f(data);
    if (data.size() < kHeader)
        return Error::fail("too short for a .msh");
    const uint32_t kind = f.u32(0);
    if (kind > 1)
        return Error::fail("a .msh of kind " + std::to_string(kind) + ", which isn't known");
    jointed = kind == 1;
    const uint32_t vertexCount = f.u32(20);
    const uint32_t faceCount = f.u32(24);
    const uint32_t verticesAt = f.u32(32);
    const uint32_t facesAt = f.u32(36);
    const uint32_t smoothingAt = f.u32(48);
    if (!f.holds(verticesAt, vertexCount, 12) || !f.holds(facesAt, faceCount, 16) ||
        !f.holds(smoothingAt, faceCount, 4))
        return Error::fail("the .msh's vertices or faces aren't in the file");
    vertices.resize(vertexCount);
    for (size_t i = 0; i < vertices.size(); i++)
        vertices[i] = f.vec3(verticesAt + i * 12);
    faces.resize(faceCount);
    for (size_t i = 0; i < faces.size(); i++) {
        const size_t at = facesAt + i * 16;
        faces[i].vertices = {f.u32(at), f.u32(at + 4), f.u32(at + 8)};
        faces[i].normal = f.u32(at + 12);
        faces[i].smoothing = f.u32(smoothingAt + i * 4);
    }

    if (jointed) {
        const uint32_t partsAt = f.u32(60);
        const uint32_t frameAt = f.u32(64);
        // The parts end where the frame starts.
        if (partsAt > frameAt || (frameAt - partsAt) % kPart != 0 || !f.holds(frameAt, 1, 20))
            return Error::fail("the .msh's parts aren't in the file");
        for (size_t at = partsAt; at < frameAt; at += kPart)
            parts.push_back({f.u32(at), f.u32(at + 4), f.u32(at + 8), f.u32(at + 12)});
        const uint32_t nodesAt = f.u32(frameAt);
        bounds = {f.vec3(size_t(frameAt) + 4), f.f32(size_t(frameAt) + 16)};
        if (!f.holds(nodesAt, parts.size(), Node::kSize))
            return Error::fail("the .msh's nodes aren't in the file");
        for (size_t i = 0; i < parts.size(); i++)
            nodes.push_back(Node::read(f, nodesAt + i * Node::kSize));
    } else {
        bounds = {f.vec3(4), f.f32(16)};
        parts = {{0, vertexCount, 0, faceCount}};
        nodes = {{0, Node::kNone, Node::kNone, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}, {}}};
    }

    for (const Part &part : parts) {
        if (uint64_t(part.firstVertex) + part.vertexCount > vertexCount ||
            uint64_t(part.firstFace) + part.faceCount > faceCount)
            return Error::fail("a part of the .msh has vertices or faces that aren't there");
        for (size_t i = part.firstFace; i < size_t(part.firstFace) + part.faceCount; i++)
            for (const uint32_t v : faces[i].vertices)
                if (v >= part.vertexCount)
                    return Error::fail("a face of the .msh has a vertex that isn't there");
    }
    std::vector<gfx::Mat4> places;
    if (Error e = placeParts(nodes, parts.size(), places))
        return e;
    return f.failed() ? Error::fail("the .msh is cut short") : Error{};
}

FaceSurface FaceSurface::read(Fields &fields, size_t offset) {
    FaceSurface surface;
    surface.texture = fields.u32(offset);
    surface.flags = fields.u32(offset + 4);
    for (size_t corner = 0; corner < 3; corner++)
        surface.uv[corner] = {fields.f32(offset + 8 + corner * 8), fields.f32(offset + 12 + corner * 8)};
    return surface;
}

Error FaceMap::parse(const std::vector<uint8_t> &data, size_t faceCount) {
    constexpr size_t kMaterialSize = 48;
    *this = {};
    Fields f(data);
    const uint32_t layoutAt = f.u32(0);
    const uint32_t materialsAt = f.u32(4);
    const uint32_t surfacesAt = f.u32(layoutAt);
    const uint32_t indicesAt = f.u32(size_t(layoutAt) + 4);
    const uint32_t surfaces = f.u32(size_t(layoutAt) + 8);
    if (f.failed())
        return Error::fail("too short for an .fmp");
    if (!f.holds(surfacesAt, surfaces, FaceSurface::kSize) || !f.holds(indicesAt, faceCount, 4))
        return Error::fail("the .fmp's surfaces or faces aren't in the file");
    // How many materials there are isn't said: they are the rest of the file.
    if (materialsAt)
        for (size_t at = materialsAt; f.holds(at, 1, kMaterialSize); at += kMaterialSize)
            materials.push_back(f.vec3(at));
    faces.reserve(faceCount);
    for (size_t i = 0; i < faceCount; i++) {
        const uint32_t index = f.u32(indicesAt + i * 4);
        if (index >= surfaces)
            return Error::fail("a face of the .fmp has a surface that isn't there");
        faces.push_back(FaceSurface::read(f, surfacesAt + size_t(index) * FaceSurface::kSize));
        const uint32_t flags = faces.back().flags;
        if ((flags & FaceSurface::kMaterial) && (flags & FaceSurface::kMaterialMask) >= materials.size())
            return Error::fail("a face of the .fmp has a material that isn't there");
    }
    return {};
}

} // namespace reluva::legochess
