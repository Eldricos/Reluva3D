// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mesh builders and their faces.

#include "common/maths.h"
#include "emulation/x86/directx/retained.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <tuple>
#include <unordered_map>

namespace reluva::x86::rm {

namespace {

constexpr uint32_t kColorFromVertex = 1; // D3DRMCOLOR_FROMVERTEX
// D3DRMGENERATENORMALS_
constexpr uint32_t kPrecompact = 1;
constexpr uint32_t kUseCreaseAngle = 2;

Vector added(const Vector &a, const Vector &b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

// Takes SetTexture, SetMaterial, SetColor and the like, a face's or for
// every face of a builder; false for any other.
bool setLook(Face &face, std::string_view m, Cpu &c) {
    if (m == "SetColor")
        face.color = c.arg(1);
    else if (m == "SetColorRGB")
        face.color = colorRgb(asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3)));
    else if (m == "SetTexture")
        face.texture = face.s->com.shared<Texture>(c.arg(1));
    else if (m == "SetMaterial")
        face.material = face.s->com.shared<Material>(c.arg(1));
    else if (m == "SetTextureTopology")
        face.mapping = (c.arg(1) ? kMapWrapU : 0) | (c.arg(2) ? kMapWrapV : 0);
    else
        return false;
    face.geometry->version++;
    return true;
}

} // namespace

const ComInterface *Face::query(const std::string &iid) {
    return iid == s->interfaces.face.iid || iid == kIidObject ? &s->interfaces.face : nullptr;
}

std::unique_ptr<RmObject> Face::copy() const {
    auto o = std::make_unique<Face>(*this);
    o->geometry = std::make_shared<Geometry>(*geometry);
    o->inMesh = false;
    return o;
}

Vector Face::normal() const {
    Vector sum{};
    for (size_t i = 1; i + 1 < corners.size(); ++i) {
        const Vector &a = geometry->vertices[corners[0].vertex].position;
        const Vector &b = geometry->vertices[corners[i].vertex].position;
        const Vector &d = geometry->vertices[corners[i + 1].vertex].position;
        sum = added(sum, cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]}, {d[0] - a[0], d[1] - a[1], d[2] - a[2]}));
    }
    return normalized(sum);
}

Vector Face::normalAt(size_t corner) const {
    const uint32_t n = corners[corner].normal;
    return n < geometry->normals.size() ? geometry->normals[n] : normal();
}

std::optional<uint32_t> Face::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (setLook(*this, m, c))
        return kRmOk;
    if (m == "AddVertex") {
        corners.push_back({uint32_t(geometry->vertices.size()), kNoNormal});
        Mesh::Vertex v;
        v.position = {asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3))};
        v.color = color;
        geometry->vertices.push_back(v);
        geometry->version++;
        return kRmOk;
    }
    if (m == "AddVertexAndNormalIndexed") { // (vertex, normal), the builder's
        if (!inMesh || c.arg(1) >= geometry->vertices.size() || c.arg(2) >= geometry->normals.size())
            return kRmErrBadValue;
        corners.push_back({c.arg(1), c.arg(2)});
        geometry->version++;
        return kRmOk;
    }
    if (m == "GetColor")
        return color;
    if (m == "GetTexture")
        return s->give(c.arg(1), texture, s->interfaces.texture);
    if (m == "GetMaterial")
        return s->give(c.arg(1), material, s->interfaces.material);
    if (m == "GetTextureTopology") { // (wrap u out, wrap v out)
        if (c.valid(c.arg(1), 4))
            c.write32(c.arg(1), (mapping & kMapWrapU) != 0);
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), (mapping & kMapWrapV) != 0);
        return kRmOk;
    }
    if (m == "GetNormal") {
        writeVector(c, c.arg(1), normal());
        return kRmOk;
    }
    if (m == "GetVertexCount")
        return uint32_t(corners.size());
    if (m == "GetVertices") { // (count out, positions, normals)
        if (!c.valid(c.arg(1), 4))
            return kRmErrBadValue;
        for (size_t i = 0; i < corners.size(); ++i) {
            writeVector(c, c.arg(2) ? c.arg(2) + uint32_t(12 * i) : 0, geometry->vertices[corners[i].vertex].position);
            writeVector(c, c.arg(3) ? c.arg(3) + uint32_t(12 * i) : 0, normalAt(i));
        }
        c.write32(c.arg(1), uint32_t(corners.size()));
        return kRmOk;
    }
    // The rest are of one of its vertices.
    if (m != "GetVertex" && m != "GetVertexIndex" && m != "GetTextureCoordinateIndex" && m != "GetTextureCoordinates" &&
        m != "SetTextureCoordinates")
        return std::nullopt;
    const uint32_t i = c.arg(1);
    if (m == "GetVertexIndex" || m == "GetTextureCoordinateIndex") // a vertex has the one pair of coordinates
        return i < corners.size() ? corners[i].vertex : ~0u;
    if (i >= corners.size())
        return kRmErrBadValue;
    Mesh::Vertex &v = geometry->vertices[corners[i].vertex];
    if (m == "GetVertex") {
        writeVector(c, c.arg(2), v.position);
        writeVector(c, c.arg(3), normalAt(i));
    } else if (m == "SetTextureCoordinates") {
        v.u = asFloat(c.arg(2));
        v.v = asFloat(c.arg(3));
        geometry->version++;
    } else {
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), bits(v.u));
        if (c.valid(c.arg(3), 4))
            c.write32(c.arg(3), bits(v.v));
    }
    return kRmOk;
}

const ComInterface *MeshBuilder::query(const std::string &iid) {
    if (iid == s->interfaces.meshBuilder2.iid)
        return &s->interfaces.meshBuilder2;
    if (iid == s->interfaces.meshBuilder.iid || iid == kIidVisual || iid == kIidObject)
        return &s->interfaces.meshBuilder;
    return nullptr;
}

std::unique_ptr<RmObject> MeshBuilder::copy() const {
    auto o = std::make_unique<MeshBuilder>();
    o->s = s;
    o->name = name;
    o->appData = appData;
    o->colorSource = colorSource;
    o->perspective = perspective;
    o->quality = quality;
    o->add(*this);
    return o;
}

std::shared_ptr<Face> MeshBuilder::newFace() {
    auto face = s->make<Face>();
    face->refs = 0; // the program has none until it's given one
    face->geometry = geometry;
    face->inMesh = true;
    faces.push_back(face);
    geometry->version++;
    return face;
}

void MeshBuilder::add(const MeshBuilder &from) {
    const auto vertexBase = uint32_t(geometry->vertices.size());
    const auto normalBase = uint32_t(geometry->normals.size());
    const Geometry g = *from.geometry; // it may be this one
    const std::vector<std::shared_ptr<Face>> theirs = from.faces;
    geometry->vertices.insert(geometry->vertices.end(), g.vertices.begin(), g.vertices.end());
    geometry->normals.insert(geometry->normals.end(), g.normals.begin(), g.normals.end());
    for (const auto &f : theirs) {
        const auto face = newFace();
        face->look(*f);
        face->corners = f->corners;
        for (Face::Corner &corner : face->corners) {
            corner.vertex += vertexBase;
            if (corner.normal != kNoNormal)
                corner.normal += normalBase;
        }
    }
}

void MeshBuilder::add(const Mesh &mesh, const Matrix &to) {
    const Matrix back = inverse(to);
    for (const Mesh::Group &g : mesh.groups) {
        const auto vertexBase = uint32_t(geometry->vertices.size());
        const auto normalBase = uint32_t(geometry->normals.size());
        for (Mesh::Vertex v : g.vertices) {
            const Vector n = v.normal;
            v.position = transformPoint(v.position, to);
            if (!g.vertexColors)
                v.color = g.color;
            geometry->vertices.push_back(v);
            // By the inverse, its rows and columns changed over, or a
            // stretched surface's would lean.
            Vector turned{};
            for (size_t k = 0; k < 3; ++k)
                turned[k] = n[0] * back[k * 4] + n[1] * back[k * 4 + 1] + n[2] * back[k * 4 + 2];
            geometry->normals.push_back(to == identity() ? n : normalized(turned));
        }
        for (const auto &indices : g.faces) {
            const auto face = newFace();
            face->color = g.color;
            face->texture = g.texture;
            face->material = g.material;
            face->mapping = g.mapping & (kMapWrapU | kMapWrapV);
            for (const uint32_t i : indices)
                face->corners.push_back({vertexBase + i, normalBase + i});
        }
    }
}

uint32_t MeshBuilder::addFaces(Cpu &c) {
    const uint32_t vertexCount = c.arg(1);
    const uint32_t normalCount = c.arg(3);
    if (vertexCount > 1u << 20 || normalCount > 1u << 20 || !c.valid(c.arg(2), 12 * vertexCount) ||
        (normalCount && !c.valid(c.arg(4), 12 * normalCount)))
        return kRmErrBadValue;
    const uint32_t each = normalCount ? 2 : 1;
    std::vector<std::vector<Face::Corner>> read;
    const auto vertexBase = uint32_t(geometry->vertices.size());
    const auto normalBase = uint32_t(geometry->normals.size());
    for (uint32_t at = c.arg(5);;) {
        const uint32_t count = c.valid(at, 4) ? c.read32(at) : ~0u;
        if (!count)
            break;
        if (count > 65536 || !c.valid(at + 4, 4 * each * count))
            return kRmErrBadValue;
        at += 4;
        std::vector<Face::Corner> &corners = read.emplace_back(count);
        for (Face::Corner &corner : corners) {
            corner = {c.read32(at), normalCount ? c.read32(at + 4) : 0u};
            at += 4 * each;
            if (corner.vertex >= vertexCount || (normalCount && corner.normal >= normalCount))
                return kRmErrBadValue;
            corner.vertex += vertexBase;
            corner.normal = normalCount ? corner.normal + normalBase : kNoNormal;
        }
    }
    for (uint32_t i = 0; i < vertexCount; ++i) {
        Mesh::Vertex v;
        v.position = readVector(c, c.arg(2) + 12 * i);
        v.color = 0xffffffff;
        geometry->vertices.push_back(v);
    }
    for (uint32_t i = 0; i < normalCount; ++i)
        geometry->normals.push_back(readVector(c, c.arg(4) + 12 * i));
    std::vector<std::shared_ptr<ComObject>> made;
    for (auto &corners : read) {
        const auto face = newFace();
        face->corners = std::move(corners);
        made.push_back(face);
    }
    geometry->version++;
    return c.arg(6) ? s->giveArray(c.arg(6), s->interfaces.faceArray, &s->interfaces.face, std::move(made)) : kRmOk;
}

void MeshBuilder::compact() {
    std::map<std::tuple<Vector, float, float, uint32_t>, uint32_t> kept;
    std::vector<uint32_t> now(geometry->vertices.size());
    std::vector<Mesh::Vertex> vertices;
    for (size_t i = 0; i < geometry->vertices.size(); ++i) {
        const Mesh::Vertex &v = geometry->vertices[i];
        const auto [it, isNew] = kept.try_emplace({v.position, v.u, v.v, v.color}, uint32_t(vertices.size()));
        if (isNew)
            vertices.push_back(v);
        now[i] = it->second;
    }
    geometry->vertices = std::move(vertices);
    for (const auto &face : faces)
        for (Face::Corner &corner : face->corners)
            corner.vertex = now[corner.vertex];
}

void MeshBuilder::generateNormals(std::optional<float> crease) {
    struct Use {
        Face *face;
        size_t corner;
        Vector normal;
    };
    std::vector<std::vector<Use>> uses(geometry->vertices.size());
    for (const auto &face : faces) {
        const Vector n = face->normal();
        for (size_t i = 0; i < face->corners.size(); ++i)
            uses[face->corners[i].vertex].push_back({face.get(), i, n});
    }
    geometry->normals.clear();
    for (const std::vector<Use> &around : uses) {
        // Which faces share a normal: with no crease angle, all round the
        // vertex; else those joined by an edge from it that isn't creased.
        std::vector<size_t> with(around.size());
        std::iota(with.begin(), with.end(), size_t(0));
        auto first = [&](size_t i) {
            while (with[i] != i)
                i = with[i];
            return i;
        };
        auto neighbours = [](const Use &u) {
            const auto &corners = u.face->corners;
            const size_t n = corners.size();
            return std::array{corners[(u.corner + 1) % n].vertex, corners[(u.corner + n - 1) % n].vertex};
        };
        for (size_t a = 0; a < around.size(); ++a)
            for (size_t b = a + 1; b < around.size(); ++b) {
                if (crease) {
                    const auto na = neighbours(around[a]);
                    const auto nb = neighbours(around[b]);
                    const bool edge = na[0] == nb[0] || na[0] == nb[1] || na[1] == nb[0] || na[1] == nb[1];
                    const float angle = maths::acos(std::clamp(dot(around[a].normal, around[b].normal), -1.0f, 1.0f));
                    if (!edge || angle >= *crease)
                        continue;
                }
                with[first(b)] = first(a);
            }
        std::map<size_t, uint32_t> made;
        for (size_t i = 0; i < around.size(); ++i) {
            const auto [it, isNew] = made.try_emplace(first(i), uint32_t(geometry->normals.size()));
            if (isNew)
                geometry->normals.push_back({});
            Vector &sum = geometry->normals[it->second];
            sum = added(sum, around[i].normal);
            around[i].face->corners[around[i].corner].normal = it->second;
        }
        if (around.empty() && !crease) // each vertex's is of its own number
            geometry->normals.push_back({});
    }
    for (Vector &n : geometry->normals)
        n = normalized(n);
    geometry->version++;
}

Mesh &MeshBuilder::shape(bool flat) {
    Shape &made = _shapes[flat ? 1 : 0];
    if (made.mesh && made.version == geometry->version)
        return *made.mesh;
    made.version = geometry->version;
    made.mesh = std::make_unique<Mesh>();
    Mesh &mesh = *made.mesh;
    mesh.s = s;
    mesh.deviceQuality = true;
    using Look = std::tuple<uint32_t, Texture *, Material *, uint32_t>;
    std::map<Look, size_t> groups;
    // A group's vertices, by the builder's vertex and normal; or its face,
    // where the normal is the face's own.
    std::vector<std::unordered_map<uint64_t, uint32_t>> placed;
    for (size_t f = 0; f < faces.size(); ++f) {
        const Face &face = *faces[f];
        const auto [it, isNew] = groups.try_emplace(
            Look{face.color, face.texture.get(), face.material.get(), face.mapping}, mesh.groups.size());
        if (isNew) {
            Mesh::Group &g = mesh.groups.emplace_back();
            g.color = face.color;
            g.texture = face.texture;
            g.material = face.material;
            g.mapping = face.mapping | (perspective ? kMapPerspective : 0);
            g.quality = quality;
            g.vertexColors = colorSource == kColorFromVertex;
            placed.emplace_back();
        }
        Mesh::Group &g = mesh.groups[it->second];
        const Vector own = face.normal();
        std::vector<uint32_t> indices;
        for (size_t i = 0; i < face.corners.size(); ++i) {
            const Face::Corner &corner = face.corners[i];
            const bool faces1 = flat || corner.normal >= geometry->normals.size();
            const uint64_t key = uint64_t(corner.vertex) << 32 | (faces1 ? 0x80000000u | uint32_t(f) : corner.normal);
            const auto [at, added1] = placed[it->second].try_emplace(key, uint32_t(g.vertices.size()));
            if (added1) {
                Mesh::Vertex v = geometry->vertices[corner.vertex];
                v.normal = faces1 ? own : geometry->normals[corner.normal];
                if (!g.vertexColors)
                    v.color = face.color;
                g.vertices.push_back(v);
            }
            indices.push_back(at->second);
        }
        g.faces.push_back(std::move(indices));
        g.faceIds.push_back(uint32_t(f));
    }
    return mesh;
}

uint32_t MeshBuilder::getVertices(Cpu &c) const {
    // Faces without normals among some that have them are given their own,
    // as the one form of the data has a normal for every vertex or for none.
    std::vector<Vector> normals = geometry->normals;
    std::vector<uint32_t> data;
    for (const auto &face : faces) {
        data.push_back(uint32_t(face->corners.size()));
        uint32_t own = kNoNormal;
        for (const Face::Corner &corner : face->corners) {
            data.push_back(corner.vertex);
            if (geometry->normals.empty())
                continue;
            if (corner.normal == kNoNormal && own == kNoNormal) {
                own = uint32_t(normals.size());
                normals.push_back(face->normal());
            }
            data.push_back(corner.normal == kNoNormal ? own : corner.normal);
        }
    }
    data.push_back(0);
    const uint32_t vertexCount = uint32_t(geometry->vertices.size());
    if (c.arg(6) && c.valid(c.arg(5), 4) && c.read32(c.arg(5)) < data.size())
        return kRmErrBadValue;
    if (c.arg(2) && c.valid(c.arg(2), 12 * vertexCount))
        for (uint32_t i = 0; i < vertexCount; ++i)
            writeVector(c, c.arg(2) + 12 * i, geometry->vertices[i].position);
    if (c.arg(4) && c.valid(c.arg(4), uint32_t(12 * normals.size())))
        for (uint32_t i = 0; i < normals.size(); ++i)
            writeVector(c, c.arg(4) + 12 * i, normals[i]);
    if (c.arg(6) && c.valid(c.arg(6), uint32_t(4 * data.size())))
        for (uint32_t i = 0; i < data.size(); ++i)
            c.write32(c.arg(6) + 4 * i, data[i]);
    const uint32_t counts[3] = {vertexCount, uint32_t(normals.size()), uint32_t(data.size())};
    for (int i = 0; i < 3; ++i)
        if (c.valid(c.arg(1 + 2 * i), 4))
            c.write32(c.arg(1 + 2 * i), counts[i]);
    return kRmOk;
}

std::optional<uint32_t> MeshBuilder::method(std::string_view m, const ComInterface &, Cpu &c) {
    if (auto r = facesMethod(m, c))
        return r;
    if (auto r = verticesMethod(m, c))
        return r;
    if (m == "Load") // (source, what of it, options, textures' function, argument)
        return loadMesh({c.arg(1), c.arg(2), c.arg(3), c.arg(4), c.arg(5), nullptr}, *this, *s);
    if (m == "Save") // (name, format, what)
        return saveMesh(*this, c.arg(1) ? c.string(c.arg(1)) : "", c.arg(2), c.arg(3));
    if (m == "SetColorSource" || m == "SetPerspective" || m == "SetQuality") {
        if (m == "SetPerspective")
            perspective = c.arg(1) != 0;
        else
            (m == "SetQuality" ? quality : colorSource) = c.arg(1);
        geometry->version++;
        return kRmOk;
    }
    if (m == "GetColorSource" || m == "GetPerspective" || m == "GetQuality")
        return m == "GetPerspective" ? uint32_t(perspective) : m == "GetQuality" ? quality : colorSource;
    if (m == "CreateMesh") {
        auto mesh = std::make_unique<Mesh>(shape(false));
        mesh->deviceQuality = false;
        for (Mesh::Group &g : mesh->groups)
            g.faceIds.clear();
        return s->giveNew(c.arg(1), s->adopt(std::move(mesh)), s->interfaces.mesh);
    }
    if (m == "AddMesh" || m == "AddMeshBuilder" || m == "AddFrame") {
        const auto from = s->com.shared<RmObject>(c.arg(1));
        if (const auto *builder = dynamic_cast<MeshBuilder *>(from.get()))
            add(*builder);
        else if (auto *frame = dynamic_cast<Frame *>(from.get()))
            add(*frame);
        else if (const Mesh *mesh = from ? from->mesh(false) : nullptr)
            add(*mesh, identity());
        else
            return kRmErrBadObject;
        return kRmOk;
    }
    return std::nullopt;
}

// The meshes in it and the frames under it, where they are in its parent.
void MeshBuilder::add(Frame &frame) {
    for (const Placed &p : place(frame, frame.transform))
        for (const auto &v : p.frame->visuals)
            if (auto *o = dynamic_cast<RmObject *>(v.get()); o && o != this)
                if (const Mesh *mesh = o->mesh(false))
                    add(*mesh, p.world);
}

std::optional<uint32_t> MeshBuilder::facesMethod(std::string_view m, Cpu &c) {
    if (m == "AddFace") {
        const auto face = s->com.shared<Face>(c.arg(1));
        if (!face)
            return kRmErrBadObject;
        if (face->inMesh)
            return kRmErrFaceUsed;
        const auto base = uint32_t(geometry->vertices.size());
        geometry->vertices.insert(geometry->vertices.end(), face->geometry->vertices.begin(),
                                  face->geometry->vertices.end());
        for (Face::Corner &corner : face->corners)
            corner.vertex += base;
        face->geometry = geometry;
        face->inMesh = true;
        faces.push_back(face);
        geometry->version++;
        return kRmOk;
    }
    if (m == "CreateFace")
        return s->give(c.arg(1), newFace(), s->interfaces.face);
    if (m == "AddFaces") // (vertices, positions, normals, normals', data, face array out)
        return addFaces(c);
    if (m == "GetFaceCount")
        return uint32_t(faces.size());
    if (m == "GetFace")
        return c.arg(1) < faces.size() ? s->give(c.arg(2), faces[c.arg(1)], s->interfaces.face) : kRmErrBadValue;
    if (m == "GetFaces")
        return s->giveArray(c.arg(1), s->interfaces.faceArray, &s->interfaces.face, {faces.begin(), faces.end()});
    if (m == "SetColor" || m == "SetColorRGB" || m == "SetTexture" || m == "SetMaterial" || m == "SetTextureTopology") {
        for (const auto &face : faces)
            setLook(*face, m, c);
        return kRmOk;
    }
    return std::nullopt;
}

std::optional<uint32_t> MeshBuilder::verticesMethod(std::string_view m, Cpu &c) {
    std::vector<Mesh::Vertex> &vertices = geometry->vertices;
    std::vector<Vector> &normals = geometry->normals;
    if (m == "AddVertex" || m == "AddNormal") { // (x, y, z): its number
        const Vector v{asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3))};
        geometry->version++;
        if (m == "AddNormal") {
            normals.push_back(v);
            return uint32_t(normals.size() - 1);
        }
        Mesh::Vertex vertex;
        vertex.position = v;
        vertex.color = 0xffffffff;
        vertices.push_back(vertex);
        return uint32_t(vertices.size() - 1);
    }
    if (m == "GetVertexCount")
        return uint32_t(vertices.size());
    if (m == "GetVertices")
        return getVertices(c);
    if (m == "ReserveSpace") {
        vertices.reserve(std::min(c.arg(1), 1u << 20));
        normals.reserve(std::min(c.arg(2), 1u << 20));
        faces.reserve(std::min(c.arg(3), 1u << 20));
        return kRmOk;
    }
    if (m == "Scale" || m == "Translate") {
        const Vector by{asFloat(c.arg(1)), asFloat(c.arg(2)), asFloat(c.arg(3))};
        for (Mesh::Vertex &v : vertices)
            for (size_t k = 0; k < 3; ++k)
                v.position[k] = m == "Scale" ? v.position[k] * by[k] : v.position[k] + by[k];
        if (m == "Scale" && by[0] != 0 && by[1] != 0 && by[2] != 0)
            for (Vector &n : normals)
                n = normalized({n[0] / by[0], n[1] / by[1], n[2] / by[2]});
        geometry->version++;
        return kRmOk;
    }
    if (m == "GetBox") {
        const Box box = shape(false).bounds().value_or(Box{});
        writeVector(c, c.arg(1), box.low);
        writeVector(c, c.arg(1) + 12, box.high);
        return kRmOk;
    }
    if (m == "GenerateNormals" || m == "GenerateNormals2") { // 2: (crease angle, D3DRMGENERATENORMALS_)
        const uint32_t flags = m == "GenerateNormals2" ? c.arg(2) : 0;
        if (flags & kPrecompact)
            compact();
        generateNormals((flags & kUseCreaseAngle) ? std::optional(asFloat(c.arg(1))) : std::nullopt);
        return kRmOk;
    }
    // The rest are of one vertex, or normal.
    if (m != "SetVertex" && m != "SetNormal" && m != "SetTextureCoordinates" && m != "GetTextureCoordinates" &&
        m != "SetVertexColor" && m != "SetVertexColorRGB" && m != "GetVertexColor")
        return std::nullopt;
    const uint32_t i = c.arg(1);
    if (i >= (m == "SetNormal" ? normals.size() : vertices.size()))
        return m == "GetVertexColor" ? 0 : kRmErrBadValue;
    if (m == "GetVertexColor")
        return vertices[i].color;
    if (m == "GetTextureCoordinates") {
        if (c.valid(c.arg(2), 4))
            c.write32(c.arg(2), bits(vertices[i].u));
        if (c.valid(c.arg(3), 4))
            c.write32(c.arg(3), bits(vertices[i].v));
        return kRmOk;
    }
    geometry->version++;
    if (m == "SetVertexColor") {
        vertices[i].color = c.arg(2);
        return kRmOk;
    }
    if (m == "SetTextureCoordinates") {
        vertices[i].u = asFloat(c.arg(2));
        vertices[i].v = asFloat(c.arg(3));
        return kRmOk;
    }
    const Vector v{asFloat(c.arg(2)), asFloat(c.arg(3)), asFloat(c.arg(4))};
    if (m == "SetVertexColorRGB")
        vertices[i].color = colorRgb(v[0], v[1], v[2]);
    else
        (m == "SetNormal" ? normals[i] : vertices[i].position) = v;
    return kRmOk;
}

} // namespace reluva::x86::rm
