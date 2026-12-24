// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/geo.h"
#include "engines/newworlds/formats/bytes.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace reluva::newworlds {

namespace {

constexpr size_t kCornerSize = 32;
constexpr float kUvScale = 1.0f / 65536.0f;
constexpr uint32_t kMaxCount = 1u << 20;
constexpr uint32_t kMaxParts = 256;
constexpr uint32_t kMaxPartValue = 255; // sanity limit for a part's node number

struct Reader : bytes::Reader {
    GeoModel::Vec3 vec3(size_t o) const { return {f32(o), f32(o + 4), f32(o + 8)}; }
};

using bytes::hex;

bool isUnit(const GeoModel::Vec3 &v) {
    const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return std::fabs(len - 1.0f) < 0.01f;
}

} // namespace

Error parseGeo(const std::vector<uint8_t> &data, GeoModel &out) {
    out = GeoModel{};
    const Reader r{{data}};
    if (!r.has(0, 16))
        return Error::fail("model too small");
    // The file starts with face 0: its header is the file header, whose
    // second value is the face count. Every face is u32 ?, u32 ?, u32 corner
    // count, u32 part, then 32-byte corners: u32 vertex, f32 u, f32 v,
    // 20 bytes. A face's first value is the previous face's part.
    const uint32_t faceCount = r.u32(4);
    if (faceCount == 0 || faceCount > kMaxCount)
        return Error::fail("model header face count out of range");
    uint32_t partCount = 1;
    size_t p = 0;
    for (uint32_t i = 0; i < faceCount; ++i) {
        if (!r.has(p, 16))
            return Error::fail("model ends inside face " + std::to_string(i));
        GeoModel::Face face;
        face.groupA = i ? r.u32(p) : 0;
        face.groupB = i ? r.u32(p + 4) : 0;
        const uint32_t n = r.u32(p + 8);
        face.part = r.u32(p + 12);
        if (n < 3 || n > 256 || face.part >= kMaxParts || !r.has(p + 16, size_t(n) * kCornerSize))
            return Error::fail("face " + std::to_string(i) + " at " + hex(p) + " has a bad header (" +
                               std::to_string(r.u32(p)) + ", " + std::to_string(r.u32(p + 4)) + ", " +
                               std::to_string(n) + ", " + std::to_string(r.u32(p + 12)) + ")");
        p += 16;
        for (uint32_t k = 0; k < n; ++k, p += kCornerSize)
            face.corners.push_back({r.u32(p),
                                    r.f32(p + 4) * kUvScale,
                                    r.f32(p + 8) * kUvScale,
                                    {r.u32(p + 12), r.u32(p + 16), r.u32(p + 20), r.u32(p + 24), r.u32(p + 28)}});
        partCount = std::max(partCount, face.part + 1);
        out.faces.push_back(std::move(face));
    }

    // Bounds: u32 last face's part, u32 ?, u32 part count, u32 attachment
    // count, then the lowest and highest z and the radius.
    if (!r.has(p, 28) || r.u32(p) != out.faces.back().part || r.u32(p + 8) != partCount)
        return Error::fail("no bounds block after the faces at " + hex(p) + " (" +
                           std::to_string(bytes::u32Or0(r.d, p)) + ", " + std::to_string(bytes::u32Or0(r.d, p + 4)) +
                           ", " + std::to_string(bytes::u32Or0(r.d, p + 8)) + ", " +
                           std::to_string(bytes::u32Or0(r.d, p + 12)) + "; " + std::to_string(partCount) +
                           " parts)"); // (what there is of it: the file may end inside it)
    out.zMin = r.f32(p + 16);
    out.zMax = r.f32(p + 20);
    out.radius = r.f32(p + 24);
    p += 28;

    // The attachment block: u32 node count, u32 named-place count, u32 ?,
    // then 58 bytes per attachment (40 bytes, probably its orientation; a
    // chunk: u16 0x1c, u32 12, the position). 58 isn't a multiple of 4, so
    // what follows is often unaligned. The part data starts u32 size, 1, part
    // count, then the first part: 0, vertex count, the vertices and a list of
    // unit normals.
    const uint32_t attachCount = r.u32(p - 16);
    auto isPartData = [&](size_t q) {
        if (!r.has(q, 20) || r.u32(q + 4) != 1 || r.u32(q + 8) != partCount || r.u32(q + 12) != 0)
            return false;
        const uint32_t n = r.u32(q + 16);
        const size_t after = q + 20 + size_t(n) * 12;
        return n > 0 && n <= kMaxCount && r.has(after, 20) && r.u32(after) == 1 && r.u32(after + 4) > 0 &&
               isUnit(r.vec3(after + 8));
    };
    size_t partData = 0;
    const size_t expected = p + 12 + size_t(attachCount) * 58;
    if (attachCount <= kMaxCount && r.has(p, 12) && isPartData(expected)) {
        out.nodeCount = r.u32(p);
        out.placeCount = r.u32(p + 4);
        for (uint32_t i = 0; i < attachCount; ++i) {
            const size_t a = p + 12 + size_t(i) * 58;
            GeoModel::Attachment at{};
            for (int k = 0; k < 10; ++k)
                at.frame[k] = r.f32(a + 4 * size_t(k));
            at.position = r.vec3(a + 46);
            out.attachments.push_back(at);
        }
        partData = expected;
    } else {
        // Not the usual layout: search for the part data byte by byte.
        for (size_t q = p; r.has(q, 20) && !partData; ++q)
            if (isPartData(q))
                partData = q;
        if (!partData)
            return Error::fail("no part data");
    }
    p = partData + 12;

    // Each part: u32 ? (0, or 1 in ptank_l's part 1), u32 vertex count, the
    // vertices, its normal lists and its edges; parts other than the last end
    // with a u32 0.
    for (uint32_t partIndex = 0; partIndex < partCount; ++partIndex) {
        const std::string where = "part " + std::to_string(partIndex) + " at " + hex(p);
        if (partIndex > 0) {
            if (!r.has(p, 4) || r.u32(p) != 0)
                return Error::fail("no end marker before " + where);
            p += 4;
        }
        if (!r.has(p, 8) || r.u32(p) > kMaxPartValue)
            return Error::fail(where + " starts with " + std::to_string(r.has(p, 4) ? r.u32(p) : 0));
        GeoModel::Part part;
        part.node = r.u32(p);
        const uint32_t vertexCount = r.u32(p + 4);
        p += 8;
        if (vertexCount > kMaxCount || !r.has(p, size_t(vertexCount) * 12))
            return Error::fail(where + " has a bad vertex count");
        for (uint32_t i = 0; i < vertexCount; ++i, p += 12)
            part.vertices.push_back(r.vec3(p));

        // Normal lists: u32 1, u32 count, count unit vectors; repeated.
        while (r.has(p, 20) && r.u32(p) == 1 && r.u32(p + 4) > 0 && r.u32(p + 4) <= kMaxCount &&
               isUnit(r.vec3(p + 8))) {
            const uint32_t n = r.u32(p + 4);
            if (!r.has(p + 8, size_t(n) * 12))
                return Error::fail("model ends inside a normal list of part " + std::to_string(partIndex));
            std::vector<GeoModel::Vec3> list;
            for (uint32_t i = 0; i < n; ++i)
                list.push_back(r.vec3(p + 8 + size_t(i) * 12));
            part.normalLists.push_back(std::move(list));
            p += 8 + size_t(n) * 12;
        }

        // Edges: u32 0 (none, as in terrain tiles) or u32 1, u32 group count,
        // then per group u32 count and count x (u32 part, v0, v1, faceA, faceB).
        if (!r.has(p, 4) || r.u32(p) > 1)
            return Error::fail("edge list flag of part " + std::to_string(partIndex) + " not found at " + hex(p));
        if (r.u32(p) == 1) {
            if (!r.has(p, 8))
                return Error::fail("model ends at an edge list");
            const uint32_t groups = r.u32(p + 4);
            p += 8;
            for (uint32_t g = 0; g < groups; ++g) {
                if (!r.has(p, 4))
                    return Error::fail("model ends at an edge group");
                const uint32_t n = r.u32(p);
                p += 4;
                if (n > kMaxCount || !r.has(p, size_t(n) * 20))
                    return Error::fail("model ends inside an edge group");
                for (uint32_t i = 0; i < n; ++i, p += 20) {
                    if (r.u32(p) != partIndex)
                        return Error::fail("an edge at " + hex(p) + " belongs to part " + std::to_string(r.u32(p)) +
                                           ", expected " + std::to_string(partIndex));
                    part.edges.push_back({r.u32(p + 4), r.u32(p + 8), r.u32(p + 12), r.u32(p + 16)});
                }
            }
        } else {
            p += 4;
        }
        out.parts.push_back(std::move(part));
    }

    // After the parts, a u32 0 and the faces' BSP tree, in pre-order: tag 2
    // a plane (a point, a normal, a u32) and its two children; 3 a leaf (u32
    // n, n faces); 5 a deconstructed model's leaf (the same, then n pairs of
    // u32: order in its section, section); 7 an empty leaf (a u32). Then
    // u32 section count, u32 1, and per section u32 n and n faces in build
    // order. (Read if it's all there; nothing is lost without it.)
    {
        size_t q = p + 4;
        bool ok = r.has(p, 4);
        int depth = 0;
        std::vector<int> pending{1}; // nodes still to read, per level
        while (ok && !pending.empty()) {
            if (pending.back() == 0) {
                pending.pop_back();
                continue;
            }
            --pending.back();
            if (!r.has(q, 4) || ++depth > 1 << 20) {
                ok = false;
                break;
            }
            const uint32_t tag = r.u32(q);
            q += 4;
            if (tag == 2) {
                q += 28;
                pending.push_back(2);
            } else if (tag == 3 || tag == 5) {
                if (!r.has(q, 4)) {
                    ok = false;
                    break;
                }
                const size_t n = r.u32(q);
                q += 4 + 4 * n + (tag == 5 ? 8 * n : 0);
            } else if (tag == 7) {
                q += 4;
            } else {
                ok = false;
            }
        }
        if (ok && r.has(q, 8)) {
            const uint32_t count = r.u32(q);
            q += 8;
            std::vector<std::vector<uint32_t>> sections;
            for (uint32_t s = 0; s < count && s < 16 && ok; ++s) {
                if (!r.has(q, 4) || r.u32(q) > out.faces.size() || !r.has(q + 4, size_t(r.u32(q)) * 4)) {
                    ok = false;
                    break;
                }
                std::vector<uint32_t> list;
                for (uint32_t i = 0; i < r.u32(q); ++i)
                    list.push_back(r.u32(q + 4 + 4 * size_t(i)));
                q += 4 + 4 * list.size();
                sections.push_back(std::move(list));
            }
            if (ok && count <= 16)
                out.sections = std::move(sections);
        }
    }

    // Consistency: every index in range, every edge's vertices on its faces.
    for (const auto &face : out.faces)
        for (const auto &c : face.corners)
            if (c.vertex >= out.parts[face.part].vertices.size())
                return Error::fail("a face of part " + std::to_string(face.part) + " uses vertex " +
                                   std::to_string(c.vertex) + " of " +
                                   std::to_string(out.parts[face.part].vertices.size()));
    auto onFace = [&](uint32_t vertex, uint32_t face) {
        for (const auto &c : out.faces[face].corners)
            if (c.vertex == vertex)
                return true;
        return false;
    };
    for (size_t pi = 0; pi < out.parts.size(); ++pi) {
        const auto &part = out.parts[pi];
        for (size_t i = 0; i < part.edges.size(); ++i) {
            const auto &e = part.edges[i];
            const std::string name = "edge " + std::to_string(i) + " of part " + std::to_string(pi);
            if (e.v0 >= part.vertices.size() || e.v1 >= part.vertices.size() || e.faceA >= out.faces.size() ||
                e.faceB >= out.faces.size() || out.faces[e.faceA].part != pi || out.faces[e.faceB].part != pi)
                return Error::fail(name + " is out of range");
            if (!onFace(e.v0, e.faceA) || !onFace(e.v1, e.faceA) || !onFace(e.v0, e.faceB) || !onFace(e.v1, e.faceB))
                return Error::fail(name + " doesn't lie on its faces");
        }
    }
    return Error::success();
}

// Edge heights at 5 points along each side, from the model's vertices that
// lie on the side (linear in between), after the tile's rotation.
namespace {

struct D3 {
    double x;
    double y;
    double z;
};
D3 operator-(D3 a, D3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
double dot3(D3 a, D3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
D3 cross3(D3 a, D3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
D3 unit3(D3 a) {
    const double l = std::sqrt(dot3(a, a));
    return l > 0 ? D3{a.x / l, a.y / l, a.z / l} : a;
}

// The part of a polygon on one side of a line x = v (axis 0) or y = v.
std::vector<std::pair<double, double>> clipTo(const std::vector<std::pair<double, double>> &in, int axis, double v,
                                              bool above) {
    std::vector<std::pair<double, double>> out;
    for (size_t i = 0; i < in.size(); ++i) {
        const auto a = in[i];
        const auto b = in[(i + 1) % in.size()];
        double da = (axis ? a.second : a.first) - v;
        double db = (axis ? b.second : b.first) - v;
        if (!above)
            da = -da, db = -db;
        if (da >= 0)
            out.push_back(a);
        if ((da >= 0) != (db >= 0)) {
            const double t = da / (da - db);
            out.push_back({a.first + (b.first - a.first) * t, a.second + (b.second - a.second) * t});
        }
    }
    return out;
}

} // namespace

namespace {

// A face's construction cells (docs/engines/newworlds/systems/construction.md#construction): its non-empty
// cells 800 across by 1200 up its own plane; 0 for a face without any
// (degenerate, or too thin to grid).
int faceCells(const GeoModel &geo, uint32_t fi) {
    if (fi >= geo.faces.size())
        return -1;
    return int(faceGrid(geo, fi).cells.size());
}

} // namespace

FaceGrid faceGrid(const GeoModel &geo, uint32_t fi) {
    FaceGrid out;
    if (fi >= geo.faces.size())
        return out;
    const auto &face = geo.faces[fi];
    const auto &verts = geo.parts[face.part].vertices;
    const size_t n = face.corners.size();
    if (n < 3)
        return out;
    auto at = [&](size_t i) {
        const auto &v = verts[face.corners[i].vertex];
        return D3{v.x, v.y, v.z};
    };
    // The face's frame: its normal from its corners, across it along
    // normal x down (its first edge where it lies level), and up it.
    const D3 last = at(n - 1);
    const D3 a = unit3(at(0) - last);
    const D3 b = unit3(at(n - 2) - last);
    const D3 normal = unit3(cross3(a, b));
    const D3 down{0, 0, -1};
    const D3 across = std::fabs(dot3(normal, down)) < 0.9999 ? unit3(cross3(normal, down)) : a;
    // (Up as the exe takes it, normal x across (0x504d90): on a wall, the
    // sky; its rows of cells fill from the ground.)
    const D3 up = unit3(cross3(normal, across));
    std::vector<std::pair<double, double>> poly;
    double x0 = 1e30;
    double x1 = -1e30;
    double y0 = 1e30;
    double y1 = -1e30;
    for (size_t i = 0; i < n; ++i) {
        const double px = dot3(at(i), across);
        const double py = dot3(at(i), up);
        poly.push_back({px, py});
        x0 = std::min(x0, px), x1 = std::max(x1, px), y0 = std::min(y0, py), y1 = std::max(y1, py);
    }
    out.across = {across.x, across.y, across.z}, out.up = {up.x, up.y, up.z};
    const int nx = int(std::ceil((x1 - x0) / 800));
    const int ny = int(std::ceil((y1 - y0) / 1200));
    if (nx < 1 || ny < 1)
        return out;
    const double cw = (x1 - x0) / nx;
    const double ch = (y1 - y0) / ny;
    for (int iy = 0; iy < ny; ++iy)
        for (int ix = 0; ix < nx; ++ix) {
            auto q = clipTo(poly, 0, x0 + ix * cw, true);
            q = clipTo(q, 0, x0 + (ix + 1) * cw, false);
            q = clipTo(q, 1, y0 + iy * ch, true);
            q = clipTo(q, 1, y0 + (iy + 1) * ch, false);
            if (!q.empty())
                out.cells.push_back({x0 + ix * cw, x0 + (ix + 1) * cw, y0 + iy * ch, y0 + (iy + 1) * ch});
        }
    return out;
}

std::array<std::vector<std::pair<uint32_t, int>>, 4> constructionFaces(const GeoModel &geo) {
    std::array<std::vector<std::pair<uint32_t, int>>, 4> out;
    if (geo.sections.size() != 4)
        return out;
    for (size_t s = 0; s < 4; ++s)
        for (uint32_t fi : geo.sections[s])
            if (const int cells = faceCells(geo, fi); cells >= 0)
                out[s].push_back({fi, std::max(cells, 1) + 1}); // (and the face itself: see geo.h)
    return out;
}

std::array<int, 4> constructionCycles(const GeoModel &geo) {
    std::array<int, 4> out{};
    if (geo.sections.size() != 4)
        return out;
    const auto faces = constructionFaces(geo);
    for (size_t s = 0; s < 4; ++s) {
        int cycles = 2; // (the bee's first task, and an empty last)
        for (const auto &f : faces[s])
            cycles += f.second;
        out[s] = cycles;
    }
    return out;
}

TileSides tileSides(const GeoModel &geo, int rotation) {
    TileSides e;
    std::vector<std::pair<float, float>> side[4]; // (position along the side, height)
    for (const auto &part : geo.parts)
        for (const auto &v : part.vertices) {
            float x = v.x;
            float y = v.y;
            for (int k = 0; k < rotation; ++k) {
                const float t = x;
                x = -y;
                y = t;
            }
            const float h = kGroundTileSize / 2;
            if (std::fabs(x - h) < 2)
                side[0].push_back({y, v.z});
            if (std::fabs(y - h) < 2)
                side[1].push_back({x, v.z});
            if (std::fabs(x + h) < 2)
                side[2].push_back({y, v.z});
            if (std::fabs(y + h) < 2)
                side[3].push_back({x, v.z});
        }
    for (int s = 0; s < 4; ++s) {
        auto &pts = side[s];
        if (pts.empty())
            continue;
        std::sort(pts.begin(), pts.end());
        e.present[s] = true;
        for (int k = 0; k < 5; ++k) {
            const float t = -kGroundTileSize / 2 + float(k) * kGroundTileSize / 4;
            float z = pts.front().second;
            for (size_t i = 0; i + 1 < pts.size(); ++i)
                if (t >= pts[i].first && t <= pts[i + 1].first) {
                    const float span = pts[i + 1].first - pts[i].first;
                    z = span > 0 ? pts[i].second + (pts[i + 1].second - pts[i].second) * (t - pts[i].first) / span
                                 : pts[i].second;
                    break;
                }
            if (t > pts.back().first)
                z = pts.back().second;
            e.z[s][k] = z;
        }
    }
    return e;
}

// A site face's cell (faceGrid's order): the middle of the face clipped to
// it, in the model's space, and the face's normal; false if the cell
// misses the face.
bool siteCell(const GeoModel &g, uint32_t fi, size_t cell, std::array<float, 3> &at, std::array<float, 3> &normal) {
    if (fi >= g.faces.size() || g.faces[fi].part >= g.parts.size())
        return false;
    const GeoModel::Face &face = g.faces[fi];
    const auto &verts = g.parts[face.part].vertices;
    const FaceGrid grid = faceGrid(g, fi);
    if (cell >= grid.cells.size() || face.corners.size() < 3)
        return false;
    struct C {
        double px;
        double py;
        double x;
        double y;
        double z;
    };
    std::vector<C> poly;
    for (const auto &corner : face.corners) {
        if (corner.vertex >= verts.size())
            return false;
        const auto &v = verts[corner.vertex];
        poly.push_back({v.x * grid.across[0] + v.y * grid.across[1] + v.z * grid.across[2],
                        v.x * grid.up[0] + v.y * grid.up[1] + v.z * grid.up[2], v.x, v.y, v.z});
    }
    auto clip = [](const std::vector<C> &in, bool alongUp, double at, bool keepAbove) {
        std::vector<C> out;
        for (size_t i = 0; i < in.size(); ++i) {
            const C &a = in[i];
            const C &b = in[(i + 1) % in.size()];
            double da = (alongUp ? a.py : a.px) - at;
            double db = (alongUp ? b.py : b.px) - at;
            if (!keepAbove)
                da = -da, db = -db;
            if (da >= 0)
                out.push_back(a);
            if ((da >= 0) != (db >= 0)) {
                const double t = da / (da - db);
                out.push_back({a.px + (b.px - a.px) * t, a.py + (b.py - a.py) * t, a.x + (b.x - a.x) * t,
                               a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t});
            }
        }
        return out;
    };
    const auto &r = grid.cells[cell];
    poly = clip(clip(clip(clip(poly, false, r[0], true), false, r[1], false), true, r[2], true), true, r[3], false);
    if (poly.size() < 3)
        return false;
    double sx = 0;
    double sy = 0;
    double sz = 0;
    for (const C &q : poly)
        sx += q.x, sy += q.y, sz += q.z;
    at = {float(sx / double(poly.size())), float(sy / double(poly.size())), float(sz / double(poly.size()))};
    const auto &a = verts[face.corners[0].vertex];
    const auto &b = verts[face.corners[1].vertex];
    const auto &c = verts[face.corners[2].vertex];
    const float ux = b.x - a.x;
    const float uy = b.y - a.y;
    const float uz = b.z - a.z;
    const float vx = c.x - a.x;
    const float vy = c.y - a.y;
    const float vz = c.z - a.z;
    float nx = uy * vz - uz * vy;
    float ny = uz * vx - ux * vz;
    float nz = ux * vy - uy * vx;
    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (len <= 0)
        return false;
    normal = {nx / len, ny / len, nz / len};
    return true;
}

// The pose a construction bee ends a section in (WorldView's bees at
// work): the section's last face's last cell, the bee's grab tip on its
// middle and its body out along the face's outward normal.
bool sectionEndCell(const GeoModel &site, size_t section, std::array<float, 3> &at, std::array<float, 3> &normal) {
    const auto faces = constructionFaces(site);
    if (section >= faces.size() || faces[section].empty())
        return false;
    const auto &[fi, cost] = faces[section].back();
    if (!siteCell(site, fi, size_t(std::max(0, cost - 2)), at, normal))
        return false;
    normal = siteOutward(site, at, normal);
    return true;
}

std::array<float, 3> siteOutward(const GeoModel &site, const std::array<float, 3> &at, std::array<float, 3> n) {
    float cx = 0;
    float cy = 0;
    size_t nv = 0;
    for (const auto &part : site.parts)
        for (const auto &v : part.vertices)
            cx += v.x, cy += v.y, ++nv;
    if (nv)
        cx /= float(nv), cy /= float(nv);
    // Outward: up over a floor or roof, away from the middle against a
    // wall.
    if (std::abs(n[2]) > 0.7f ? n[2] < 0 : (at[0] - cx) * n[0] + (at[1] - cy) * n[1] < 0)
        n = {-n[0], -n[1], -n[2]};
    return n;
}

} // namespace reluva::newworlds
