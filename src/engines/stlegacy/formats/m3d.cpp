// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/m3d.h"

#include "common/bytes.h"
#include "common/text.h"

#include <cstring>
#include <unordered_map>

namespace reluva::stlegacy {

namespace {

// The bytes, and a place in them that stops at the first read past the
// end: every read after that gives 0.
class Cursor {
public:
    explicit Cursor(const std::vector<uint8_t> &file) : _file(file) {}

    bool ok() const { return !_failed; }
    size_t at() const { return _at; }
    size_t left() const { return _failed ? 0 : _file.size() - _at; }
    size_t failedAt() const { return _failedAt; }

    // Whether n more bytes are there; if not, the cursor fails.
    bool has(size_t n) {
        if (_failed || n > _file.size() - _at) {
            if (!_failed)
                _failedAt = _at;
            _failed = true;
            return false;
        }
        return true;
    }
    // Whether count items of size bytes each are there, without overflowing.
    bool hasItems(size_t count, size_t size) { return has(size && count > left() / size ? left() + 1 : count * size); }

    uint8_t u8() { return has(1) ? _file[_at++] : 0; }
    uint16_t u16() {
        if (!has(2))
            return 0;
        const uint16_t v = readLE16(&_file[_at]);
        _at += 2;
        return v;
    }
    uint32_t u32() {
        if (!has(4))
            return 0;
        const uint32_t v = readLE32(&_file[_at]);
        _at += 4;
        return v;
    }
    float f32() {
        const uint32_t bits = u32();
        float f;
        std::memcpy(&f, &bits, sizeof f);
        return f;
    }
    void floats(float *out, size_t n) {
        for (size_t i = 0; i < n; ++i)
            out[i] = f32();
    }
    void floats(std::vector<float> &out, size_t n) {
        if (!hasItems(n, 4))
            return;
        out.resize(n);
        floats(out.data(), n);
    }
    // A u16 length and that many Latin-1 bytes.
    std::string string() {
        const uint16_t n = u16();
        if (!has(n))
            return {};
        std::string s(reinterpret_cast<const char *>(&_file[_at]), n);
        _at += n;
        return s;
    }
    void skip(size_t n) {
        if (has(n))
            _at += n;
    }

private:
    const std::vector<uint8_t> &_file;
    size_t _at = 0;
    size_t _failedAt = 0;
    bool _failed = false;
};

// What a mesh's and its groups' reads share.
struct Context {
    float version = 0;
    size_t opaqueBytes = 0;
    size_t badIndices = 0;
};

Error readHeader(Cursor &in, M3dMagic &magic, float &version) {
    if (!in.has(14))
        return Error::fail("too short for a header");
    char head[10];
    for (char &c : head)
        c = char(in.u8());
    const std::string_view m(head, sizeof head);
    if (m == std::string_view("StarTrekDB", 10))
        magic = M3dMagic::kStarTrekDb;
    else if (m == std::string_view("Storm3D_SW", 10))
        magic = M3dMagic::kStorm3d;
    else if (m == std::string_view("Mad3D_SW\0\0", 10))
        magic = M3dMagic::kMad3d;
    else
        return Error::fail("not a model: its magic isn't one");
    version = in.f32();
    if (!(version >= kM3dOldest))
        return Error::fail(text::format("version %g, older than the program reads", double(version)));
    if (version > kM3dNewest)
        return Error::fail(text::format("version %g, newer than the program reads", double(version)));
    return Error::success();
}

M3dTexture texture(Cursor &in) {
    M3dTexture t;
    t.name = in.string();
    t.flags = in.u32();
    return t;
}

// A face group's textures from 1.94: a count before 1.99, then 4, and 5 from 2.0.
void textures(Cursor &in, float version, std::vector<M3dTexture> &out) {
    const uint32_t n = version < 1.99f ? in.u32() : version >= 2.0f ? 5 : 4;
    if (!in.hasItems(n, 6))
        return;
    for (uint32_t i = 0; i < n && in.ok(); ++i)
        out.push_back(texture(in));
}

uint32_t index(Cursor &in, bool wide) {
    return wide ? in.u32() : in.u16();
}

void group(Cursor &in, Context &c, const M3dMesh &mesh, bool named, M3dFaceGroup &g) {
    const float v = c.version;
    g.faces = in.u16();
    if (named) {
        g.material = in.string();
        if (v >= 1.94f) {
            textures(in, v, g.textures);
            g.effect = in.string();
            if (v >= 2.05f)
                g.extra = in.string();
        }
    }
    const size_t positions = mesh.positions.size() / 3;
    const size_t normals = mesh.normals.empty() ? positions : mesh.normals.size() / 3;
    const size_t texcoords = mesh.texcoords.size() / 2;
    if (v < 1.97f) {
        // Each corner a position and a coordinate, its own vertex.
        if (!in.hasItems(size_t(g.faces) * 3, 4))
            return;
        g.vertices.resize(size_t(g.faces) * 3);
        g.indices.resize(g.vertices.size());
        for (size_t i = 0; i < g.vertices.size(); ++i) {
            M3dVertex &x = g.vertices[i];
            x.position = x.normal = in.u16();
            x.texcoord = in.u16();
            g.indices[i] = uint32_t(i);
        }
    } else {
        const bool wide = v >= 2.06f;
        if (!in.hasItems(size_t(g.faces) * 3, wide ? 4 : 2))
            return;
        g.indices.resize(size_t(g.faces) * 3);
        for (uint32_t &i : g.indices)
            i = index(in, wide);
        const uint32_t count = in.u32();
        if (!in.hasItems(count, v < 2.02f ? 4 : wide ? 12 : 6))
            return;
        g.vertices.resize(count);
        for (M3dVertex &x : g.vertices) {
            x.position = index(in, wide);
            x.normal = v < 2.02f ? x.position : index(in, wide);
            x.texcoord = index(in, wide);
        }
        if (mesh.flags & M3dMesh::kTangents)
            in.floats(g.tangents, size_t(count) * 6);
    }
    for (const uint32_t i : g.indices)
        c.badIndices += i >= g.vertices.size();
    for (const M3dVertex &x : g.vertices)
        c.badIndices += (x.position >= positions) + (x.normal >= normals) + (x.texcoord >= texcoords);
    if (v > 1.991f) {
        g.hasTree = true;
        in.floats(g.treeMin, 3);
        in.floats(g.treeMax, 3);
        const size_t start = in.at();
        if (v >= 1.993f) {
            g.treeNodes = in.u32();
            if (in.hasItems(g.treeNodes, 8))
                in.skip(size_t(g.treeNodes) * 8);
        } else {
            // Two lists of 4-byte entries, not traced.
            for (int list = 0; list < 2; ++list) {
                const uint32_t n = in.u32();
                g.treeNodes += n;
                if (in.hasItems(n, 4))
                    in.skip(size_t(n) * 4);
            }
        }
        g.treeFaces = in.u32();
        if (in.hasItems(g.treeFaces, 2))
            in.skip(size_t(g.treeFaces) * 2);
        g.treeRoot = int16_t(in.u16());
        c.opaqueBytes += in.at() - start;
    }
}

void mesh(Cursor &in, Context &c, bool named, M3dMesh &m) {
    const float v = c.version;
    std::string oldTexture;
    if (v < 1.94f)
        oldTexture = in.string();
    if (v >= 1.93f)
        m.flags = in.u32();
    if (v < 1.94f) {
        const uint32_t n = v >= 1.93f ? in.u32() : 1;
        if (!in.hasItems(n, 1))
            return;
        for (uint32_t i = 0; i < n && in.ok(); ++i) {
            M3dTexture t;
            t.name = v >= 1.7f ? in.string() : oldTexture;
            t.flags = v >= 1.93f ? in.u32() : 0;
            m.oldTextures.push_back(std::move(t));
        }
        if (v >= 1.92f) {
            const size_t start = in.at();
            in.string(); // not traced
            c.opaqueBytes += in.at() - start;
        }
    }
    if (v >= 1.91f) {
        in.u16(); // 0 in every file
        c.opaqueBytes += 2;
    }
    const uint16_t positions = in.u16();
    const uint16_t normals = v >= 2.02f ? in.u16() : positions;
    const uint16_t texcoords = in.u16();
    const uint16_t groups = in.u16();
    in.floats(m.positions, size_t(positions) * 3);
    if (m.flags & M3dMesh::kNormals)
        in.floats(m.normals, size_t(normals) * 3);
    in.floats(m.texcoords, size_t(texcoords) * 2);
    if (!in.hasItems(groups, 2))
        return;
    m.groups.resize(groups);
    for (M3dFaceGroup &g : m.groups) {
        group(in, c, m, named, g);
        if (!in.ok())
            return;
    }
    m.cull = in.u8();
    if (v < 2.01f) {
        const uint16_t n = in.u16();
        in.skip(size_t(n) * 2);
        c.opaqueBytes += 2 + size_t(n) * 2;
    }
}

void node(Cursor &in, Context &c, M3dModel &model) {
    const float v = c.version;
    M3dNode n;
    if (v >= 1.96f) {
        n.name = in.string();
        n.id = in.u32();
        n.type = in.u16();
        n.parentId = in.u32();
    } else {
        n.type = in.u16();
        n.name = in.string();
        n.parentName = in.string();
    }
    in.floats(n.transform, 12);
    switch (n.type) {
    case kM3dMeshNode: {
        M3dMesh m;
        mesh(in, c, true, m);
        n.mesh = int(model.meshes.size());
        model.meshes.push_back(std::move(m));
        break;
    }
    case kM3dLight:
        n.lightType = in.u8();
        in.floats(n.lightColor, 3);
        in.floats(n.lightValues, 2);
        break;
    case kM3dSprite:
        if (v > 1.99f)
            n.text = in.string();
        break;
    case kM3dEmitter:
        n.text = in.string();
        break;
    default:
        break;
    }
    model.nodes.push_back(std::move(n));
}

void channel(Cursor &in, float v, M3dChannel &ch) {
    ch.name = in.string();
    if (v >= 1.96f)
        ch.id = in.u32();
    ch.keys = in.u16();
    ch.length = in.f32();
    ch.storedKind = in.u8();
    ch.kind = ch.storedKind == 4 || ch.storedKind == 5 ? ch.storedKind : 0;
    ch.hasTimes = in.u8() != 0;
    const size_t perKey = ch.kind == 0 ? 12 : ch.kind == 4 ? 3 : 1;
    in.floats(ch.values, ch.keys * perKey);
    if (ch.hasTimes)
        in.floats(ch.times, ch.keys);
}

Error finish(const Cursor &in, size_t fileSize, const char *what, bool &cutShort) {
    cutShort = !in.ok();
    if (!in.ok())
        return Error::fail(text::format("cut short in its %s, at %#zx", what, in.failedAt()));
    if (in.at() != fileSize)
        return Error::fail(
            text::format("%zu bytes left over after its %s, at %#zx", fileSize - in.at(), what, in.at()));
    return Error::success();
}

} // namespace

Error readM3d(const std::vector<uint8_t> &file, M3dModel &out) {
    out = M3dModel();
    Cursor in(file);
    if (Error err = readHeader(in, out.magic, out.version))
        return err;
    Context c;
    const float v = c.version = out.version;
    if (v < 1.7f) {
        const uint16_t n = in.u16();
        for (uint16_t i = 0; i < n && in.ok(); ++i) {
            M3dOldTexture t;
            t.name = in.string();
            t.file = in.string();
            t.value = in.u32();
            for (uint8_t &b : t.bytes)
                b = in.u8();
            out.oldTextures.push_back(std::move(t));
        }
    }
    const uint16_t materials = in.u16();
    for (uint16_t i = 0; i < materials && in.ok(); ++i) {
        M3dMaterial m;
        m.name = in.string();
        in.floats(m.ambient, 3);
        in.floats(m.diffuse, 3);
        in.floats(m.specular, 3);
        m.power = in.f32();
        if (v <= 1.4f)
            m.model = uint32_t(in.u8()) - 1;
        else if (v <= 1.98f)
            m.model = in.u8();
        else
            m.model = in.u32();
        if (v >= 1.99f)
            m.flags = in.u32();
        else if (v >= 1.9f)
            m.flags = in.u8();
        out.materials.push_back(std::move(m));
    }
    if (!in.ok())
        return finish(in, file.size(), "materials", out.cutShort);
    const uint16_t nodes = in.u16();
    for (uint16_t i = 0; i < nodes && in.ok(); ++i)
        node(in, c, out);
    if (!in.ok())
        return finish(in, file.size(), "nodes", out.cutShort);
    const uint16_t channels = in.u16();
    for (uint16_t i = 0; i < channels && in.ok(); ++i) {
        M3dChannel ch;
        channel(in, v, ch);
        out.channels.push_back(std::move(ch));
    }
    if (v >= 1.96f)
        out.nextNodeId = in.u32();
    if (v >= 1.6f) {
        const uint16_t refs = in.u16();
        for (uint16_t i = 0; i < refs && in.ok(); ++i) {
            M3dAnimationRef r;
            r.type = in.u8();
            r.node = in.string();
            r.channel = in.string();
            if (v >= 1.8f)
                r.value = in.u32();
            out.animationRefs.push_back(std::move(r));
        }
    }
    out.opaqueBytes = c.opaqueBytes;
    out.badIndices = c.badIndices;
    if (Error err = finish(in, file.size(), "animations", out.cutShort))
        return err;
    // Parents: by id from 1.96, else by name.
    std::unordered_map<uint32_t, int> byId;
    std::unordered_map<std::string, int> byName;
    for (size_t i = 0; i < out.nodes.size(); ++i) {
        byId.emplace(out.nodes[i].id, int(i));
        byName.emplace(text::toLower(out.nodes[i].name), int(i));
    }
    for (M3dNode &n : out.nodes) {
        if (v >= 1.96f) {
            const auto it = byId.find(n.parentId);
            n.parent = n.parentId && it != byId.end() ? it->second : -1;
        } else {
            const auto it = byName.find(text::toLower(n.parentName));
            n.parent = !n.parentName.empty() && it != byName.end() ? it->second : -1;
        }
    }
    return Error::success();
}

Error readM3dChunkFile(const std::vector<uint8_t> &file, bool geometry, M3dChunkFile &out) {
    out = M3dChunkFile();
    out.geometry = geometry;
    Cursor in(file);
    if (Error err = readHeader(in, out.magic, out.version))
        return err;
    Context c;
    const float v = c.version = out.version;
    if (!geometry) {
        const uint32_t n = in.u32();
        if (!in.hasItems(n, 8))
            return finish(in, file.size(), "materials", out.cutShort);
        for (uint32_t i = 0; i < n && in.ok(); ++i) {
            M3dChunkMaterial m;
            m.name = in.string();
            textures(in, v, m.textures);
            m.effect = in.string();
            if (v >= 2.05f)
                m.extra = in.string();
            out.materials.push_back(std::move(m));
        }
        out.tail = in.u32();
        return finish(in, file.size(), "materials", out.cutShort);
    }
    in.floats(out.vectorA, 3);
    out.valueA = in.f32();
    in.floats(out.vectorB, 3);
    out.valueB = in.f32();
    const uint32_t n = in.u32();
    if (!in.hasItems(n, 12))
        return finish(in, file.size(), "chunks", out.cutShort);
    for (uint32_t i = 0; i < n && in.ok(); ++i) {
        M3dChunk chunk;
        chunk.inherit = in.u32();
        mesh(in, c, false, chunk.mesh);
        for (M3dFaceGroup &g : chunk.mesh.groups)
            g.chunkMaterial = int32_t(in.u32());
        out.chunks.push_back(std::move(chunk));
    }
    out.opaqueBytes = c.opaqueBytes;
    out.badIndices = c.badIndices;
    return finish(in, file.size(), "chunks", out.cutShort);
}

int m3dFindNode(const M3dModel &model, const std::string &name) {
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (text::equalsIgnoreCase(model.nodes[i].name, name))
            return int(i);
    return -1;
}

std::vector<int> m3dChildren(const M3dModel &model, int node) {
    std::vector<int> out;
    for (size_t i = 0; i < model.nodes.size(); ++i)
        if (model.nodes[i].parent == node)
            out.push_back(int(i));
    return out;
}

size_t m3dTriangles(const M3dMesh &mesh) {
    size_t n = 0;
    for (const M3dFaceGroup &g : mesh.groups)
        n += g.faces;
    return n;
}

} // namespace reluva::stlegacy
