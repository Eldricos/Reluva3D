// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained.h"

#include <algorithm>

namespace reluva::x86::rm {

namespace {

Mesh::Vertex readVertex(Cpu &c, uint32_t p) {
    return {readVector(c, p), readVector(c, p + 12), asFloat(c.read32(p + 24)), asFloat(c.read32(p + 28)),
            c.read32(p + 32)};
}

void writeVertex(Cpu &c, uint32_t p, const Mesh::Vertex &v) {
    writeVector(c, p, v.position);
    writeVector(c, p + 12, v.normal);
    c.write32(p + 24, bits(v.u));
    c.write32(p + 28, bits(v.v));
    c.write32(p + 32, v.color);
}

} // namespace

const ComInterface *Mesh::query(const std::string &iid) {
    return iid == s->interfaces.mesh.iid || iid == kIidVisual || iid == kIidObject ? &s->interfaces.mesh : nullptr;
}

const std::optional<std::array<Vector, 2>> &Mesh::bounds() {
    if (!_boundsMade) {
        _bounds.reset();
        for (const Group &g : groups)
            for (const Vertex &v : g.vertices) {
                if (!_bounds)
                    _bounds = std::array<Vector, 2>{v.position, v.position};
                for (size_t k = 0; k < 3; ++k) {
                    (*_bounds)[0][k] = std::min((*_bounds)[0][k], v.position[k]);
                    (*_bounds)[1][k] = std::max((*_bounds)[1][k], v.position[k]);
                }
            }
        _boundsMade = true;
    }
    return _bounds;
}

std::optional<uint32_t> Mesh::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (m.substr(0, 3) != "Get") // anything but a Get may change the vertices
        _boundsMade = false;
    if (m == "AddGroup") { // (vertices, faces, vertices a face, face data, id out)
        const uint32_t vertexCount = c.arg(1);
        const uint32_t faceCount = c.arg(2);
        const uint32_t perFace = c.arg(3);
        uint32_t at = c.arg(4);
        Group g;
        g.vertices.resize(vertexCount);
        g.vertsPerFace = perFace;
        for (uint32_t f = 0; f < faceCount; ++f) {
            uint32_t n = perFace;
            if (!n) {
                if (!c.valid(at, 4))
                    return kRmErrBadValue;
                n = c.read32(at);
                at += 4;
            }
            if (n > 1024 || !c.valid(at, 4 * n))
                return kRmErrBadValue;
            std::vector<uint32_t> face(n);
            for (uint32_t i = 0; i < n; ++i, at += 4) {
                face[i] = c.read32(at);
                if (face[i] >= vertexCount)
                    return kRmErrBadValue;
            }
            g.faces.push_back(std::move(face));
        }
        groups.push_back(std::move(g));
        if (c.valid(c.arg(5), 4))
            c.write32(c.arg(5), uint32_t(groups.size() - 1));
        return kRmOk;
    }
    if (m == "SetVertices" || m == "GetVertices") { // (group, first, count, D3DRMVERTEX*)
        Group *g = group(c.arg(1));
        const uint32_t first = c.arg(2);
        const uint32_t count = c.arg(3);
        if (!g || first > g->vertices.size() || count > g->vertices.size() - first || !c.valid(c.arg(4), 36 * count))
            return kRmErrBadValue;
        for (uint32_t i = 0; i < count; ++i) {
            if (m == "SetVertices")
                g->vertices[first + i] = readVertex(c, c.arg(4) + 36 * i);
            else
                writeVertex(c, c.arg(4) + 36 * i, g->vertices[first + i]);
        }
        return kRmOk;
    }
    if (m == "GetGroupCount")
        return uint32_t(groups.size());
    if (m == "Scale" || m == "Translate") { // every vertex, of every group
        const Vector v{asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3))};
        for (Group &g : groups)
            for (Vertex &x : g.vertices)
                for (size_t k = 0; k < 3; ++k)
                    x.position[k] = m == "Scale" ? x.position[k] * v[k] : x.position[k] + v[k];
        return kRmOk;
    }
    if (m == "GetBox") { // D3DRMBOX: the smallest and largest corners
        Vector lo{1e30f, 1e30f, 1e30f};
        Vector hi{-1e30f, -1e30f, -1e30f};
        for (const Group &g : groups)
            for (const Vertex &x : g.vertices)
                for (size_t k = 0; k < 3; ++k) {
                    lo[k] = std::min(lo[k], x.position[k]);
                    hi[k] = std::max(hi[k], x.position[k]);
                }
        writeVector(c, c.arg(1), lo);
        writeVector(c, c.arg(1) + 12, hi);
        return kRmOk;
    }
    Group *g = group(c.arg(1));
    if (m.rfind("SetGroup", 0) == 0 || m.rfind("GetGroup", 0) == 0) {
        if (!g)
            return kRmErrBadValue;
        if (m == "SetGroupColor") {
            g->color = c.arg(2);
        } else if (m == "SetGroupColorRGB") {
            g->color = colorRgb(asFloat(c.arg(2)), asFloat(c.arg(3)), asFloat(c.arg(4)));
        } else if (m == "SetGroupMapping") {
            g->mapping = c.arg(2);
        } else if (m == "SetGroupQuality") {
            g->quality = c.arg(2);
        } else if (m == "SetGroupMaterial") {
            g->material = s->com.shared<Material>(c.arg(2));
        } else if (m == "SetGroupTexture") {
            g->texture = s->com.shared<Texture>(c.arg(2));
        } else if (m == "GetGroupColor") {
            return g->color;
        } else if (m == "GetGroupMapping") {
            return g->mapping;
        } else if (m == "GetGroupQuality") {
            return g->quality;
        } else if (m == "GetGroupMaterial" || m == "GetGroupTexture") { // (group, out), AddRef'd
            if (!c.valid(c.arg(2), 4))
                return kRmErrBadValue;
            std::shared_ptr<ComObject> o = m == "GetGroupMaterial" ? std::shared_ptr<ComObject>(g->material)
                                                                   : std::shared_ptr<ComObject>(g->texture);
            c.write32(c.arg(2),
                      o ? s->com.pointer(o, m == "GetGroupMaterial" ? s->interfaces.material : s->interfaces.texture)
                        : 0);
            if (o)
                o->refs++;
        } else if (m == "GetGroup") { // (group, vertices*, faces*, vertices a face*, data size*, data*)
            uint32_t size = 0;
            for (const auto &f : g->faces)
                size += uint32_t(f.size()) + (g->vertsPerFace ? 0 : 1);
            const uint32_t values[4] = {uint32_t(g->vertices.size()), uint32_t(g->faces.size()), g->vertsPerFace, size};
            for (int i = 0; i < 4; ++i)
                if (c.arg(2 + i) && c.valid(c.arg(2 + i), 4))
                    c.write32(c.arg(2 + i), values[i]);
            if (c.arg(6) && c.valid(c.arg(6), 4 * size)) {
                uint32_t at = c.arg(6);
                for (const auto &f : g->faces) {
                    if (!g->vertsPerFace)
                        c.write32(at, uint32_t(f.size())), at += 4;
                    for (uint32_t i : f)
                        c.write32(at, i), at += 4;
                }
            }
        } else {
            return std::nullopt;
        }
        return kRmOk;
    }
    return std::nullopt;
}

} // namespace reluva::x86::rm
