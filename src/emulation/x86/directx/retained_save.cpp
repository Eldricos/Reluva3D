// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Save methods: a mesh builder, or a frame and what's in it, as a .x file.

#include "common/x_file.h"
#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <cstdio>
#include <tuple>

namespace reluva::x86::rm {

namespace {

// D3DRMXOFFORMAT
constexpr uint32_t kBinary = 0;
constexpr uint32_t kText = 2;
// D3DRMXOFSAVE_
constexpr uint32_t kNormals = 1;
constexpr uint32_t kTextureCoordinates = 2;
constexpr uint32_t kMaterials = 4;
constexpr uint32_t kTextureNames = 8;
constexpr uint32_t kTemplates = 16;
constexpr uint32_t kTextureTopology = 32;

// Those of the objects written here, as the format's documentation has them.
const char *const kTemplateText = R"(template Vector {
<3D82AB5E-62DA-11cf-AB39-0020AF71E433>
FLOAT x;
FLOAT y;
FLOAT z;
}
template Coords2d {
<F6F23F44-7686-11cf-8F52-0040333594A3>
FLOAT u;
FLOAT v;
}
template Matrix4x4 {
<F6F23F45-7686-11cf-8F52-0040333594A3>
array FLOAT matrix[16];
}
template ColorRGBA {
<35FF44E0-6C7C-11cf-8F52-0040333594A3>
FLOAT red;
FLOAT green;
FLOAT blue;
FLOAT alpha;
}
template ColorRGB {
<D3E16E81-7835-11cf-8F52-0040333594A3>
FLOAT red;
FLOAT green;
FLOAT blue;
}
template IndexedColor {
<1630B820-7842-11cf-8F52-0040333594A3>
DWORD index;
ColorRGBA indexColor;
}
template Boolean {
<4885AE61-78E8-11cf-8F52-0040333594A3>
WORD truefalse;
}
template Boolean2d {
<4885AE63-78E8-11cf-8F52-0040333594A3>
Boolean u;
Boolean v;
}
template Material {
<3D82AB4D-62DA-11cf-AB39-0020AF71E433>
ColorRGBA faceColor;
FLOAT power;
ColorRGB specularColor;
ColorRGB emissiveColor;
[...]
}
template TextureFilename {
<A42790E1-7810-11cf-8F52-0040333594A3>
STRING filename;
}
template MeshFace {
<3D82AB5F-62DA-11cf-AB39-0020AF71E433>
DWORD nFaceVertexIndices;
array DWORD faceVertexIndices[nFaceVertexIndices];
}
template MeshFaceWraps {
<4885AE62-78E8-11cf-8F52-0040333594A3>
DWORD nFaceWrapValues;
array Boolean2d faceWrapValues[nFaceWrapValues];
}
template MeshTextureCoords {
<F6F23F40-7686-11cf-8F52-0040333594A3>
DWORD nTextureCoords;
array Coords2d textureCoords[nTextureCoords];
}
template MeshMaterialList {
<F6F23F42-7686-11cf-8F52-0040333594A3>
DWORD nMaterials;
DWORD nFaceIndexes;
array DWORD faceIndexes[nFaceIndexes];
[Material]
}
template MeshNormals {
<F6F23F43-7686-11cf-8F52-0040333594A3>
DWORD nNormals;
array Vector normals[nNormals];
DWORD nFaceNormals;
array MeshFace faceNormals[nFaceNormals];
}
template MeshVertexColors {
<1630B821-7842-11cf-8F52-0040333594A3>
DWORD nVertexColors;
array IndexedColor vertexColors[nVertexColors];
}
template Mesh {
<3D82AB44-62DA-11cf-AB39-0020AF71E433>
DWORD nVertices;
array Vector vertices[nVertices];
DWORD nFaces;
array MeshFace faces[nFaces];
[...]
}
template FrameTransformMatrix {
<F6F23F41-7686-11cf-8F52-0040333594A3>
Matrix4x4 frameMatrix;
}
template Frame {
<3D82AB46-62DA-11cf-AB39-0020AF71E433>
[...]
}
)";

class Saver {
public:
    Saver(uint32_t format, uint32_t contents) : _w(format == kBinary), _contents(contents) {
        if (contents & kTemplates)
            _w.templates(kTemplateText);
    }

    void mesh(const MeshBuilder &b) {
        const Geometry &g = *b.geometry;
        _w.begin("Mesh", b.name);
        const size_t vertices = g.vertices.size();
        _w.whole(uint32_t(vertices), ";");
        for (size_t i = 0; i < vertices; ++i)
            vector(g.vertices[i].position, i + 1 == vertices);
        faces(b, [](const Face &f, size_t corner) { return f.corners[corner].vertex; });
        if (_contents & kTextureTopology)
            wraps(b);
        if (_contents & kNormals)
            normals(b);
        if (_contents & kTextureCoordinates) {
            _w.begin("MeshTextureCoords");
            _w.whole(uint32_t(vertices), ";");
            for (size_t i = 0; i < vertices; ++i) {
                _w.real(g.vertices[i].u, ";");
                _w.real(g.vertices[i].v, i + 1 == vertices ? ";;" : ";,");
            }
            _w.end();
        }
        if (_contents & kMaterials) {
            if (b.colorSource) {
                _w.begin("MeshVertexColors");
                _w.whole(uint32_t(vertices), ";");
                for (size_t i = 0; i < vertices; ++i) {
                    _w.whole(uint32_t(i), ";");
                    color(g.vertices[i].color, i + 1 == vertices ? ";;;" : ";;,");
                }
                _w.end();
            }
            materials(b);
        }
        _w.end();
    }

    void frame(Frame &f) {
        _w.begin("Frame", f.name);
        _w.begin("FrameTransformMatrix");
        for (size_t i = 0; i < 16; ++i)
            _w.real(f.transform[i], i == 15 ? ";;" : ",");
        _w.end();
        for (const auto &v : f.visuals) {
            auto *o = dynamic_cast<RmObject *>(v.get());
            if (const auto *b = dynamic_cast<MeshBuilder *>(o)) {
                mesh(*b);
            } else if (const Mesh *m = o ? o->mesh(false) : nullptr) {
                const auto made = f.s->make<MeshBuilder>();
                made->name = o->name;
                made->add(*m, identity());
                mesh(*made);
            }
        }
        for (const auto &child : f.children)
            frame(*child);
        _w.end();
    }

    uint32_t save(Win32Process &process, const std::string &path) {
        const uint32_t handle = process.openFile(path, "wb");
        if (!handle)
            return kRmErrBadFile;
        const std::vector<uint8_t> bytes = _w.finish();
        const bool whole = std::fwrite(bytes.data(), 1, bytes.size(), process.file(handle)->file) == bytes.size();
        process.closeFile(handle);
        return whole ? kRmOk : kRmErrBadFile;
    }

private:
    xfile::Writer _w;
    uint32_t _contents;

    void vector(const Vector &v, bool last) {
        _w.real(v[0], ";");
        _w.real(v[1], ";");
        _w.real(v[2], last ? ";;" : ";,");
    }
    // A colour's red, green, blue and alpha.
    void color(uint32_t c, const char *after) {
        for (const int shift : {16, 8, 0})
            _w.real(float(c >> shift & 255) / 255, ";");
        _w.real(float(c >> 24) / 255, after);
    }
    // Each face's number of corners, and what `of` gives for each.
    template<class Of>
    void faces(const MeshBuilder &b, Of of) {
        _w.whole(uint32_t(b.faces.size()), ";");
        for (size_t f = 0; f < b.faces.size(); ++f) {
            const Face &face = *b.faces[f];
            const size_t corners = face.corners.size();
            const char *const end = f + 1 == b.faces.size() ? ";;" : ";,";
            _w.whole(uint32_t(corners), corners ? ";" : end);
            for (size_t i = 0; i < corners; ++i)
                _w.whole(of(face, i), i + 1 == corners ? end : ",");
        }
    }
    void wraps(const MeshBuilder &b) {
        _w.begin("MeshFaceWraps");
        _w.whole(uint32_t(b.faces.size()), ";");
        for (const auto &face : b.faces) {
            _w.whole((face->mapping & kMapWrapU) ? 1 : 0, ";");
            _w.whole((face->mapping & kMapWrapV) ? 1 : 0, face == b.faces.back() ? ";;" : ";,");
        }
        _w.end();
    }
    void normals(const MeshBuilder &b) {
        // Corners without one are given their face's.
        std::vector<Vector> all = b.geometry->normals;
        const size_t given = all.size();
        for (const auto &face : b.faces)
            for (const Face::Corner &corner : face->corners)
                if (corner.normal >= given)
                    all.push_back(face->normal());
        _w.begin("MeshNormals");
        _w.whole(uint32_t(all.size()), ";");
        for (size_t i = 0; i < all.size(); ++i)
            vector(all[i], i + 1 == all.size());
        size_t own = given;
        faces(b, [&](const Face &f, size_t corner) {
            const uint32_t n = f.corners[corner].normal;
            return n < given ? n : uint32_t(own++);
        });
        _w.end();
    }
    void materials(const MeshBuilder &b) {
        using Look = std::tuple<uint32_t, Material *, Texture *>;
        std::vector<Look> looks;
        std::vector<uint32_t> which;
        for (const auto &face : b.faces) {
            const Look look{face->color, face->material.get(), face->texture.get()};
            const auto at = std::find(looks.begin(), looks.end(), look);
            which.push_back(uint32_t(at - looks.begin()));
            if (at == looks.end())
                looks.push_back(look);
        }
        if (looks.empty())
            return;
        _w.begin("MeshMaterialList");
        _w.whole(uint32_t(looks.size()), ";");
        _w.whole(uint32_t(which.size()), ";");
        for (size_t i = 0; i < which.size(); ++i)
            _w.whole(which[i], i + 1 == which.size() ? ";" : ",");
        for (const auto &[faceColor, material, texture] : looks) {
            _w.begin("Material", material ? material->name : "");
            color(faceColor, ";;");
            _w.real(material ? material->power : 0, ";");
            vector(material ? material->specular : Vector{}, true);
            vector(material ? material->emissive : Vector{}, true);
            if ((_contents & kTextureNames) && texture && !texture->name.empty()) {
                _w.begin("TextureFilename");
                _w.string(texture->name);
                _w.end();
            }
            _w.end();
        }
        _w.end();
    }
};

} // namespace

uint32_t saveMesh(MeshBuilder &mesh, const std::string &path, uint32_t format, uint32_t contents) {
    if (format != kBinary && format != kText)
        return kRmErrBadValue;
    Saver saver(format, contents);
    saver.mesh(mesh);
    return saver.save(mesh.s->process, path);
}

uint32_t saveFrame(Frame &frame, const std::string &path, uint32_t format, uint32_t contents) {
    if (format != kBinary && format != kText)
        return kRmErrBadValue;
    Saver saver(format, contents);
    saver.frame(frame);
    return saver.save(frame.s->process, path);
}

} // namespace reluva::x86::rm
