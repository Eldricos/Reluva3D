// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/formats/model.h"

#include "common/bytes.h"
#include "engines/factor5/formats/read.h"

#include <algorithm>
#include <map>
#include <utility>

namespace reluva::factor5 {

namespace {

constexpr size_t kFileHeader = 8;
constexpr size_t kModelName = 16;
constexpr size_t kPartName = 9;      // of a part's 10-byte record
constexpr size_t kMeshNameSize = 12; // where the mesh is, its name, its node
constexpr size_t kPointName = 7;
constexpr size_t kPointHeader = 8;

// What a face carries, by its flags; and in its kind, that it has normals.
constexpr uint32_t kFaceTextured = 0x04;
constexpr uint32_t kFaceQuad = 0x08;
constexpr uint32_t kFaceCornerColors = 0x10;
constexpr uint32_t kFaceCornerNormals = 0x20;
constexpr uint8_t kKindNormals = 0x20;

Vector readVector(const uint8_t *p) {
    return {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
}

/** Reads one file: each step false when something is outside it. */
class Reader {
public:
    explicit Reader(std::span<const uint8_t> data) : _data(data) {}

    bool model(size_t at, Model &out) {
        if (!has(at, kModelHeaderSize))
            return false;
        out.name = readName(_data, at, kModelName);
        out.low = readVector(&_data[at + 92]);
        out.high = readVector(&_data[at + 104]);
        _nodes.clear();
        _meshes.clear();
        return nodes(u32(at + 20), out) && meshes(u32(at + 24), out) && nodeNames(u32(at + 40), out) &&
               meshNames(u32(at + 44), out) && points(u32(at + 48), out);
    }

private:
    bool has(uint64_t at, uint64_t size) const { return inside(_data, at, size); }
    uint32_t u32(size_t at) const { return readLE32(&_data[at]); }
    uint16_t u16(size_t at) const { return readLE16(&_data[at]); }

    // The list of nodes: how many, how many meshes, then each one's flags and place.
    bool nodes(size_t at, Model &out) {
        if (!has(at, 4) || !has(at + 4, uint64_t(u16(at)) * 8))
            return false;
        const size_t count = u16(at);
        for (size_t i = 0; i < count; ++i) {
            const size_t node = u32(at + 4 + i * 8 + 4);
            if (!has(node, kModelNodeSize))
                return false;
            Model::Node n;
            n.flags = u32(at + 4 + i * 8);
            const size_t parent = u32(node + 8);
            if (parent != 0) {
                // A node comes after the one it hangs from, so there are no loops.
                const auto it = _nodes.find(parent);
                if (it == _nodes.end())
                    return false;
                n.parent = int(it->second);
            }
            n.pivot = readVector(&_data[node + 80]);
            n.scale = readVector(&_data[node + 92]);
            for (size_t c = 0; c < 4; ++c)
                n.rotation[c] = readFloat(&_data[node + 104 + c * 4]);
            n.shift = readVector(&_data[node + 120]);
            _nodes.emplace(node, i);
            out.nodes.push_back(std::move(n));
        }
        return true;
    }

    // For each node in turn, where its meshes are, ending in a 0.
    bool meshes(size_t at, Model &out) {
        at += 4;
        for (size_t n = 0; n < out.nodes.size(); ++n)
            for (;; at += 4) {
                if (!has(at, 4))
                    return false;
                const size_t place = u32(at);
                if (place == 0) {
                    at += 4;
                    break;
                }
                Model::Mesh mesh;
                if (!readMesh(place, mesh))
                    return false;
                _meshes[place] = {n, out.nodes[n].meshes.size()};
                out.nodes[n].meshes.push_back(std::move(mesh));
            }
        return true;
    }

    bool vectors(size_t at, size_t count, std::vector<std::array<int16_t, 3>> &out) const {
        if (!has(at, uint64_t(count) * 8))
            return false;
        for (size_t i = 0; i < count; ++i) {
            const uint8_t *p = &_data[at + i * 8];
            out.push_back({readSigned16(p), readSigned16(p + 2), readSigned16(p + 4)});
        }
        return true;
    }

    bool readMesh(size_t at, Model::Mesh &out) const {
        if (!has(at, kModelMeshSize) || !vectors(u32(at + 36), u32(at + 20), out.vertices) ||
            !vectors(u32(at + 40), u32(at + 24), out.normals))
            return false;
        const size_t list = u32(at + 32);
        if (list == 0)
            return true;
        if (!has(list, 16))
            return false;
        size_t face = u32(list + 8);
        for (uint32_t i = 0; i < u32(list + 12); ++i) {
            Model::Face f;
            if (!readFace(face, out, f))
                return false;
            out.faces.push_back(f);
        }
        return true;
    }

    bool readFace(size_t &at, const Model::Mesh &mesh, Model::Face &out) const {
        if (!has(at, 20))
            return false;
        const size_t size = size_t(_data[at + 7]) * 4;
        if (!has(at, size))
            return false;
        out.flags = u32(at);
        out.corners = out.flags & kFaceQuad ? 4 : 3;
        out.textured = out.flags & kFaceTextured;
        out.hasNormals = _data[at + 5] & kKindNormals;
        out.material = u16(at + 10);
        const size_t corners = size_t(out.corners);
        const bool cornerNormals = out.flags & kFaceCornerNormals;
        const bool cornerColors = out.flags & kFaceCornerColors;
        const size_t colorsAt = 20 + (out.hasNormals ? (cornerNormals ? 8 : 4) : 0);
        const size_t uvAt = colorsAt + (cornerColors ? corners : 1) * 4;
        if (size != uvAt + (out.textured ? corners * 4 : 0))
            return false;
        for (size_t c = 0; c < corners; ++c) {
            out.vertices[c] = u16(at + 12 + c * 2);
            if (out.vertices[c] >= mesh.vertices.size())
                return false;
            if (out.hasNormals) {
                out.normals[c] = u16(at + 20 + (cornerNormals ? c * 2 : 0));
                if (out.normals[c] >= mesh.normals.size())
                    return false;
            }
            std::copy_n(&_data[at + colorsAt + (cornerColors ? c * 4 : 0)], 4, out.colors[c].begin());
            if (out.textured)
                out.uv[c] = {readSigned16(&_data[at + uvAt + c * 4]), readSigned16(&_data[at + uvAt + c * 4 + 2])};
        }
        at += size;
        return true;
    }

    // Every node's name but the first's, which has none.
    bool nodeNames(size_t at, Model &out) const {
        for (size_t i = 1; at != 0 && i < out.nodes.size(); ++i, at += kPartName + 1) {
            if (!has(at, kPartName + 1))
                return false;
            const size_t node = _data[at + kPartName];
            if (node >= out.nodes.size())
                return false;
            out.nodes[node].name = readName(_data, at, kPartName);
        }
        return true;
    }

    bool meshNames(size_t at, Model &out) const {
        for (; at != 0 && has(at, 4) && u32(at) != 0; at += kMeshNameSize) {
            const auto it = _meshes.find(u32(at));
            if (!has(at, kMeshNameSize) || it == _meshes.end())
                return false;
            out.nodes[it->second.first].meshes[it->second.second].name = readName(_data, at + 4, kPointName);
        }
        return true;
    }

    // Names, each with how many places share it and then the places.
    bool points(size_t at, Model &out) const {
        while (at != 0) {
            if (!has(at, kPointHeader))
                return false;
            if (_data[at] == 0)
                break;
            const size_t count = _data[at + kPointName];
            if (!has(at + kPointHeader, uint64_t(count) * kModelPointSize))
                return false;
            const std::string name = readName(_data, at, kPointName);
            at += kPointHeader;
            for (size_t i = 0; i < count; ++i, at += kModelPointSize)
                out.points.push_back(
                    {name, readVector(&_data[at]), readVector(&_data[at + 12]), readVector(&_data[at + 24])});
        }
        return true;
    }

    std::span<const uint8_t> _data;
    std::map<size_t, size_t> _nodes;                     // where a node is -> its number
    std::map<size_t, std::pair<size_t, size_t>> _meshes; // where a mesh is -> its node, and its number there
};

} // namespace

Error parseModels(std::span<const uint8_t> data, std::vector<Model> &out) {
    out.clear();
    const Error damaged = Error::fail("The model is damaged");
    if (data.size() < kFileHeader)
        return damaged;
    const uint64_t count = readLE32(data.data());
    if (!inside(data, kFileHeader, count * kModelHeaderSize))
        return damaged;
    Reader reader(data);
    for (size_t i = 0; i < count; ++i) {
        Model model;
        if (!reader.model(kFileHeader + i * kModelHeaderSize, model))
            return damaged;
        out.push_back(std::move(model));
    }
    return Error::success();
}

Vector placeInModel(const Model &model, int node, Vector point) {
    for (; node >= 0; node = model.nodes[size_t(node)].parent) {
        const Model::Node &n = model.nodes[size_t(node)];
        Vector v{};
        for (size_t c = 0; c < 3; ++c)
            v[c] = (point[c] - n.pivot[c]) * n.scale[c];
        // Turned by the quaternion: v + 2w(q x v) + 2q x (q x v).
        const float w = n.rotation[0];
        const Vector q = {n.rotation[1], n.rotation[2], n.rotation[3]};
        const auto cross = [](const Vector &a, const Vector &b) -> Vector {
            return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        };
        const Vector t = cross(q, v);
        const Vector u = cross(q, t);
        for (size_t c = 0; c < 3; ++c)
            point[c] = v[c] + 2 * (w * t[c] + u[c]) + n.pivot[c] + n.shift[c];
    }
    return point;
}

} // namespace reluva::factor5
