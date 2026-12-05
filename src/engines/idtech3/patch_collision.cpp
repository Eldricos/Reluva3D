// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/patch_collision.h"

#include <algorithm>
#include <cmath>

namespace reluva::idtech3 {

namespace {

using Vec3 = PatchShape::Vec3;

constexpr int kMaxGrid = 129;
// The original's tolerances (0x40dca0 and the calls it makes).
constexpr float kPointEpsilon = 0.1f;     // points the same; a point on a plane
constexpr float kNormalEpsilon = 0.0001f; // normals the same
constexpr float kDistEpsilon = 0.02f;     // distances the same
constexpr float kSubdivide = 16;          // how far a curve may stray from its chord
constexpr float kMapBounds = 65535;
// Bevels a facet may have besides its 4 edges and the surface plane turned
// round: the original's facet holds 26 borders.
constexpr int kMaxBorders = 26;

Vec3 sub(const Vec3 &a, const Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vec3 mid(const Vec3 &a, const Vec3 &b) {
    return {(a[0] + b[0]) * 0.5f, (a[1] + b[1]) * 0.5f, (a[2] + b[2]) * 0.5f};
}
float dot(const Vec3 &a, const Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
Vec3 cross(const Vec3 &a, const Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
float normalize(Vec3 &v) {
    const float len = std::sqrt(dot(v, v));
    if (len != 0)
        for (float &c : v)
            c /= len;
    return len;
}
BspPlane flipped(const BspPlane &p) {
    return {{-p.normal[0], -p.normal[1], -p.normal[2]}, -p.dist};
}

// The grid of points, indexed [column][row]; refining it inserts and
// removes columns, and turning it over makes rows of them.
struct Grid {
    int width = 0;
    int height = 0;
    bool wrapWidth = false; // its first and last columns meet (a closed curve)
    bool wrapHeight = false;
    std::vector<Vec3> points = std::vector<Vec3>(size_t(kMaxGrid) * kMaxGrid);

    Vec3 &at(int i, int j) { return points[size_t(i) * kMaxGrid + size_t(j)]; }
    const Vec3 &at(int i, int j) const { return points[size_t(i) * kMaxGrid + size_t(j)]; }

    static bool same(const Vec3 &a, const Vec3 &b) {
        for (size_t k = 0; k < 3; ++k)
            if (std::abs(a[k] - b[k]) > kPointEpsilon)
                return false;
        return true;
    }

    void setWrapWidth() {
        wrapWidth = true;
        for (int j = 0; j < height && wrapWidth; ++j)
            wrapWidth = same(at(0, j), at(width - 1, j));
    }

    void removeColumn(int i) {
        for (int j = 0; j < height; ++j)
            for (int k = i + 1; k < width; ++k)
                at(k - 1, j) = at(k, j);
        --width;
    }

    // Each column of control points between two on the curve is replaced
    // by points on the curve: dropped where every row's curve stays within
    // kSubdivide of its chord, else the curve halved (its midpoint added)
    // and both halves looked at again.
    void subdivideColumns() {
        for (int i = 0; i + 2 < width;) {
            bool needed = false;
            for (int j = 0; j < height && !needed; ++j) {
                const Vec3 &a = at(i, j);
                const Vec3 &b = at(i + 1, j);
                const Vec3 &c = at(i + 2, j);
                const Vec3 curve = mid(mid(a, b), mid(b, c));
                Vec3 off = sub(curve, mid(a, c));
                needed = normalize(off) >= kSubdivide;
            }
            if (!needed || width + 2 > kMaxGrid) {
                removeColumn(i + 1);
                ++i;
                continue;
            }
            for (int j = 0; j < height; ++j) {
                const Vec3 a = at(i, j);
                const Vec3 b = at(i + 1, j);
                const Vec3 c = at(i + 2, j);
                for (int k = width - 1; k > i + 1; --k)
                    at(k + 2, j) = at(k, j);
                at(i + 1, j) = mid(a, b);
                at(i + 2, j) = mid(mid(a, b), mid(b, c));
                at(i + 3, j) = mid(b, c);
            }
            width += 2;
        }
    }

    void removeDegenerateColumns() {
        for (int i = 0; i + 1 < width; ++i) {
            bool degenerate = true;
            for (int j = 0; j < height && degenerate; ++j)
                degenerate = same(at(i, j), at(i + 1, j));
            if (degenerate) {
                removeColumn(i + 1);
                --i;
            }
        }
    }

    void transpose() {
        std::vector<Vec3> turned(points.size());
        for (int i = 0; i < width; ++i)
            for (int j = 0; j < height; ++j)
                turned[size_t(j) * kMaxGrid + size_t(i)] = at(i, j);
        points.swap(turned);
        std::swap(width, height);
        std::swap(wrapWidth, wrapHeight);
    }
};

// A convex polygon on a plane, cut down by the facet's borders.
using Winding = std::vector<Vec3>;

// A square on the plane, `half` from its middle to each side.
Winding baseWinding(const BspPlane &p, float half) {
    size_t major = 0;
    for (size_t k = 1; k < 3; ++k)
        if (std::abs(p.normal[k]) > std::abs(p.normal[major]))
            major = k;
    Vec3 up{};
    up[major == 2 ? 0 : 2] = 1;
    const float d = dot(up, p.normal);
    for (size_t k = 0; k < 3; ++k)
        up[k] -= d * p.normal[k];
    normalize(up);
    const Vec3 right = cross(up, p.normal);
    Winding w(4);
    for (size_t k = 0; k < 3; ++k) {
        const float org = p.normal[k] * p.dist;
        const float u = up[k] * half;
        const float r = right[k] * half;
        w[0][k] = org - r + u;
        w[1][k] = org + r + u;
        w[2][k] = org + r - u;
        w[3][k] = org - r - u;
    }
    return w;
}

// Keeps what's in front of the plane (within `epsilon` counting as on it);
// empty if nothing is.
void chop(Winding &w, const BspPlane &p, float epsilon) {
    const size_t n = w.size();
    if (!n)
        return;
    std::vector<float> dists(n + 1);
    std::vector<int> sides(n + 1); // 1 front, -1 back, 0 on
    bool front = false;
    bool back = false;
    for (size_t i = 0; i < n; ++i) {
        dists[i] = dot(w[i], p.normal) - p.dist;
        sides[i] = dists[i] > epsilon ? 1 : dists[i] < -epsilon ? -1 : 0;
        front |= sides[i] > 0;
        back |= sides[i] < 0;
    }
    if (!front) {
        w.clear();
        return;
    }
    if (!back)
        return;
    dists[n] = dists[0];
    sides[n] = sides[0];
    Winding out;
    for (size_t i = 0; i < n; ++i) {
        const Vec3 &a = w[i];
        if (sides[i] >= 0)
            out.push_back(a);
        if (sides[i] == 0 || sides[i + 1] == 0 || sides[i + 1] == sides[i])
            continue;
        const Vec3 &b = w[(i + 1) % n];
        const float t = dists[i] / (dists[i] - dists[i + 1]);
        Vec3 m{};
        for (size_t k = 0; k < 3; ++k) {
            // exactly on an axial plane, without rounding
            if (p.normal[k] == 1)
                m[k] = p.dist;
            else if (p.normal[k] == -1)
                m[k] = -p.dist;
            else
                m[k] = a[k] + t * (b[k] - a[k]);
        }
        out.push_back(m);
    }
    w.swap(out);
}

class Builder {
public:
    Builder(PatchShape &shape, const PatchSizes &sizes) : _shape(shape), _sizes(sizes) {}
    void build(const Grid &grid);

private:
    // The plane through three points, normal (c - a) x (b - a); false if
    // they're in a line.
    static bool planeFromPoints(BspPlane &p, const Vec3 &a, const Vec3 &b, const Vec3 &c) {
        p.normal = cross(sub(c, a), sub(b, a));
        if (normalize(p.normal) == 0)
            return false;
        p.dist = dot(a, p.normal);
        return true;
    }
    static bool planeEqual(const BspPlane &p, const BspPlane &q, bool &isFlipped) {
        auto equal = [&](const BspPlane &r) {
            for (size_t k = 0; k < 3; ++k)
                if (std::abs(p.normal[k] - r.normal[k]) >= kNormalEpsilon)
                    return false;
            return std::abs(p.dist - r.dist) < kDistEpsilon;
        };
        isFlipped = false;
        if (equal(q))
            return true;
        isFlipped = true;
        return equal(flipped(q));
    }
    int addPlane(const BspPlane &p) {
        _shape.planes.push_back(p);
        return int(_shape.planes.size()) - 1;
    }
    // A triangle's plane: one already made that the three points lie on
    // (facing the same half of the way), so neighbours in one plane share it.
    int findPlane(const Vec3 &a, const Vec3 &b, const Vec3 &c) {
        BspPlane p;
        if (!planeFromPoints(p, a, b, c))
            return -1;
        for (size_t i = 0; i < _shape.planes.size(); ++i) {
            const BspPlane &q = _shape.planes[i];
            if (dot(p.normal, q.normal) < 0)
                continue;
            auto on = [&](const Vec3 &v) { return std::abs(dot(v, q.normal) - q.dist) <= kPointEpsilon; };
            if (on(a) && on(b) && on(c))
                return int(i);
        }
        return addPlane(p);
    }
    // A bevel's plane, either way round.
    int findPlane(const BspPlane &p, bool &isFlipped) {
        for (size_t i = 0; i < _shape.planes.size(); ++i)
            if (planeEqual(_shape.planes[i], p, isFlipped))
                return int(i);
        isFlipped = false;
        return addPlane(p);
    }
    int gridPlane(int i, int j, int tri) const {
        const int p = plane(i, j, tri);
        return p != -1 ? p : plane(i, j, !tri);
    }
    int &plane(int i, int j, int tri) { return _gridPlanes[(size_t(i) * kMaxGrid + size_t(j)) * 2 + size_t(tri)]; }
    int plane(int i, int j, int tri) const { return _gridPlanes[(size_t(i) * kMaxGrid + size_t(j)) * 2 + size_t(tri)]; }
    // A plane standing on one of a cell's edges, square to the triangle
    // beside it: where a facet has no neighbour to be bounded by.
    int edgePlane(const Grid &grid, int i, int j, int edge);
    void setBorderInward(PatchShape::Facet &facet, const Grid &grid, int i, int j, int which);
    bool validate(PatchShape::Facet &facet);
    void addBevels(PatchShape::Facet &facet);
    BspPlane outward(const PatchShape::Border &b) const {
        const BspPlane &p = _shape.planes[size_t(b.plane)];
        return b.inward ? p : flipped(p);
    }
    PatchShape::Border *bordersOf(PatchShape::Facet &facet) { return &_shape.borders[size_t(facet.firstBorder)]; }
    void addFacet(const Grid &grid, int i, int j, int which, int surface, const std::array<int, 4> &borders, int count);

    PatchShape &_shape;
    const PatchSizes &_sizes;
    std::vector<int> _gridPlanes = std::vector<int>(size_t(kMaxGrid) * kMaxGrid * 2, -1);
};

int Builder::edgePlane(const Grid &grid, int i, int j, int edge) {
    Vec3 a{};
    Vec3 b{};
    int tri = 0;
    bool reversed = false;
    switch (edge) {
    case 0: // top
        a = grid.at(i, j);
        b = grid.at(i + 1, j);
        break;
    case 1: // right
        a = grid.at(i + 1, j);
        b = grid.at(i + 1, j + 1);
        break;
    case 2: // bottom
        a = grid.at(i, j + 1);
        b = grid.at(i + 1, j + 1);
        tri = 1;
        reversed = true;
        break;
    case 3: // left
        a = grid.at(i, j);
        b = grid.at(i, j + 1);
        tri = 1;
        reversed = true;
        break;
    case 4: // the diagonal, from the first triangle
        a = grid.at(i + 1, j + 1);
        b = grid.at(i, j);
        break;
    default: // the diagonal, from the second
        a = grid.at(i, j);
        b = grid.at(i + 1, j + 1);
        tri = 1;
        break;
    }
    const int p = gridPlane(i, j, tri);
    if (p == -1)
        return -1;
    Vec3 up = a;
    for (size_t k = 0; k < 3; ++k)
        up[k] += 4 * _shape.planes[size_t(p)].normal[k];
    return reversed ? findPlane(b, a, up) : findPlane(a, b, up);
}

void Builder::setBorderInward(PatchShape::Facet &facet, const Grid &grid, int i, int j, int which) {
    std::array<Vec3, 4> pts{};
    int count = 3;
    if (which == -1) {
        pts = {grid.at(i, j), grid.at(i + 1, j), grid.at(i + 1, j + 1), grid.at(i, j + 1)};
        count = 4;
    } else if (which == 0) {
        pts = {grid.at(i, j), grid.at(i + 1, j), grid.at(i + 1, j + 1)};
    } else {
        pts = {grid.at(i + 1, j + 1), grid.at(i, j + 1), grid.at(i, j)};
    }
    PatchShape::Border *borders = bordersOf(facet);
    for (int k = 0; k < facet.numBorders; ++k) {
        PatchShape::Border &b = borders[k];
        if (b.plane == -1)
            continue;
        const BspPlane &p = _shape.planes[size_t(b.plane)];
        int front = 0;
        int back = 0;
        for (int l = 0; l < count; ++l) {
            const float d = dot(pts[size_t(l)], p.normal) - p.dist;
            front += d > kPointEpsilon;
            back += d < -kPointEpsilon;
        }
        if (!front && !back)
            b.plane = -1; // the facet is flat in it: no use as a border
        else
            b.inward = front && !back;
    }
}

bool Builder::validate(PatchShape::Facet &facet) {
    if (facet.surfacePlane == -1)
        return false;
    Winding w = baseWinding(_shape.planes[size_t(facet.surfacePlane)], _sizes.square);
    const PatchShape::Border *borders = bordersOf(facet);
    for (int k = 0; k < facet.numBorders; ++k) {
        if (borders[k].plane == -1)
            return false;
        chop(w, outward(borders[k]), kPointEpsilon);
    }
    if (w.empty())
        return false;
    facet.mins = {kMapBounds, kMapBounds, kMapBounds};
    facet.maxs = {-kMapBounds, -kMapBounds, -kMapBounds};
    for (const Vec3 &v : w)
        for (size_t k = 0; k < 3; ++k) {
            facet.mins[k] = std::min(facet.mins[k], v[k]);
            facet.maxs[k] = std::max(facet.maxs[k], v[k]);
        }
    for (size_t k = 0; k < 3; ++k)
        if (facet.maxs[k] - facet.mins[k] > _sizes.widest ||
            (_sizes.onMap && (facet.mins[k] >= kMapBounds || facet.maxs[k] <= -kMapBounds)))
            return false;
    return true;
}

// Planes that stop a box's corners slipping past a facet's edges: the
// axial planes of its bounds, and planes along its slanting edges square
// to an axis, each kept only if the facet lies wholly behind it. Last, the
// facet's own plane turned round.
void Builder::addBevels(PatchShape::Facet &facet) {
    const BspPlane &surface = _shape.planes[size_t(facet.surfacePlane)];
    Winding w = baseWinding(surface, _sizes.square);
    for (int k = 0; k < facet.numBorders; ++k) {
        const PatchShape::Border &b = bordersOf(facet)[k];
        if (b.plane != facet.surfacePlane)
            chop(w, outward(b), kPointEpsilon);
    }
    if (w.empty())
        return;
    Vec3 mins{kMapBounds, kMapBounds, kMapBounds};
    Vec3 maxs{-kMapBounds, -kMapBounds, -kMapBounds};
    for (const Vec3 &v : w)
        for (size_t k = 0; k < 3; ++k) {
            mins[k] = std::min(mins[k], v[k]);
            maxs[k] = std::max(maxs[k], v[k]);
        }
    auto present = [&](const BspPlane &p) {
        bool isFlipped = false;
        if (planeEqual(_shape.planes[size_t(facet.surfacePlane)], p, isFlipped))
            return true;
        for (int k = 0; k < facet.numBorders; ++k)
            if (planeEqual(_shape.planes[size_t(bordersOf(facet)[k].plane)], p, isFlipped))
                return true;
        return false;
    };
    auto add = [&](const BspPlane &p) {
        bool isFlipped = false;
        const int index = findPlane(p, isFlipped);
        _shape.borders.push_back({index, isFlipped});
        ++facet.numBorders;
    };
    for (size_t axis = 0; axis < 3; ++axis)
        for (int dir = -1; dir <= 1; dir += 2) {
            BspPlane p;
            p.normal[axis] = float(dir);
            p.dist = dir == 1 ? maxs[axis] : -mins[axis];
            if (!present(p) && facet.numBorders < kMaxBorders - 1)
                add(p);
        }
    for (size_t j = 0; j < w.size(); ++j) {
        Vec3 edge = sub(w[j], w[(j + 1) % w.size()]);
        if (normalize(edge) < 0.5f)
            continue;
        // snapped to an axis when within kNormalEpsilon of one
        bool axial = false;
        for (size_t k = 0; k < 3 && !axial; ++k)
            if (std::abs(std::abs(edge[k]) - 1) < kNormalEpsilon)
                axial = true;
        if (axial)
            continue;
        for (size_t axis = 0; axis < 3; ++axis)
            for (int dir = -1; dir <= 1; dir += 2) {
                Vec3 along{};
                along[axis] = float(dir);
                BspPlane p;
                p.normal = cross(edge, along);
                if (normalize(p.normal) < 0.5f)
                    continue;
                p.dist = dot(w[j], p.normal);
                const bool behind = std::all_of(
                    w.begin(), w.end(), [&](const Vec3 &v) { return dot(v, p.normal) - p.dist <= kPointEpsilon; });
                if (!behind || present(p) || facet.numBorders >= kMaxBorders - 1)
                    continue;
                bool isFlipped = false;
                const int index = findPlane(p, isFlipped);
                // A bevel that would cut the facet away isn't one.
                Winding cut = w;
                chop(cut, outward({index, isFlipped}), kPointEpsilon);
                if (cut.empty())
                    continue;
                _shape.borders.push_back({index, isFlipped});
                ++facet.numBorders;
            }
    }
    _shape.borders.push_back({facet.surfacePlane, true});
    ++facet.numBorders;
}

void Builder::addFacet(const Grid &grid, int i, int j, int which, int surface, const std::array<int, 4> &borders,
                       int count) {
    PatchShape::Facet facet;
    facet.surfacePlane = surface;
    facet.firstBorder = int(_shape.borders.size());
    facet.numBorders = count;
    for (int k = 0; k < count; ++k)
        _shape.borders.push_back({borders[size_t(k)], false});
    setBorderInward(facet, grid, i, j, which);
    if (!validate(facet)) {
        _shape.borders.resize(size_t(facet.firstBorder));
        return;
    }
    addBevels(facet);
    _shape.facets.push_back(facet);
}

void Builder::build(const Grid &grid) {
    for (int i = 0; i + 1 < grid.width; ++i)
        for (int j = 0; j + 1 < grid.height; ++j) {
            plane(i, j, 0) = findPlane(grid.at(i, j), grid.at(i + 1, j), grid.at(i + 1, j + 1));
            plane(i, j, 1) = findPlane(grid.at(i + 1, j + 1), grid.at(i, j + 1), grid.at(i, j));
        }
    enum { kTop, kRight, kBottom, kLeft };
    for (int i = 0; i + 1 < grid.width; ++i)
        for (int j = 0; j + 1 < grid.height; ++j) {
            // Each side bounded by the neighbouring triangle's plane, or
            // where there's none, or it's this one's, by an edge plane.
            std::array<int, 4> side{-1, -1, -1, -1};
            if (j > 0)
                side[kTop] = plane(i, j - 1, 1);
            else if (grid.wrapHeight)
                side[kTop] = plane(i, grid.height - 2, 1);
            if (side[kTop] == -1 || side[kTop] == plane(i, j, 0))
                side[kTop] = edgePlane(grid, i, j, 0);
            if (j < grid.height - 2)
                side[kBottom] = plane(i, j + 1, 0);
            else if (grid.wrapHeight)
                side[kBottom] = plane(i, 0, 0);
            if (side[kBottom] == -1 || side[kBottom] == plane(i, j, 1))
                side[kBottom] = edgePlane(grid, i, j, 2);
            if (i > 0)
                side[kLeft] = plane(i - 1, j, 0);
            else if (grid.wrapWidth)
                side[kLeft] = plane(grid.width - 2, j, 0);
            if (side[kLeft] == -1 || side[kLeft] == plane(i, j, 1))
                side[kLeft] = edgePlane(grid, i, j, 3);
            if (i < grid.width - 2)
                side[kRight] = plane(i + 1, j, 1);
            else if (grid.wrapWidth)
                side[kRight] = plane(0, j, 1);
            if (side[kRight] == -1 || side[kRight] == plane(i, j, 0))
                side[kRight] = edgePlane(grid, i, j, 1);

            const int tri0 = plane(i, j, 0);
            const int tri1 = plane(i, j, 1);
            if (tri0 == tri1) {
                if (tri0 != -1)
                    addFacet(grid, i, j, -1, tri0, {side[kTop], side[kRight], side[kBottom], side[kLeft]}, 4);
                continue;
            }
            // Two triangles, each bounded on the diagonal by the other's
            // plane.
            int diagonal = tri1 != -1 ? tri1 : side[kBottom] != -1 ? side[kBottom] : edgePlane(grid, i, j, 4);
            addFacet(grid, i, j, 0, tri0, {side[kTop], side[kRight], diagonal, -1}, 3);
            diagonal = tri0 != -1 ? tri0 : side[kTop] != -1 ? side[kTop] : edgePlane(grid, i, j, 5);
            addFacet(grid, i, j, 1, tri1, {side[kBottom], side[kLeft], diagonal, -1}, 3);
        }
}

} // namespace

bool PatchShape::build(const BspVertex *control, int width, int height, const PatchSizes &sizes) {
    planes.clear();
    facets.clear();
    borders.clear();
    if (width <= 2 || height <= 2 || !(width & 1) || !(height & 1) || width > kMaxGrid || height > kMaxGrid)
        return false;
    Grid grid;
    grid.width = width;
    grid.height = height;
    for (int i = 0; i < width; ++i)
        for (int j = 0; j < height; ++j)
            grid.at(i, j) = control[size_t(j) * size_t(width) + size_t(i)].pos;
    // Both ways: the columns, then (turned over) the rows.
    grid.setWrapWidth();
    grid.subdivideColumns();
    grid.removeDegenerateColumns();
    grid.transpose();
    grid.setWrapWidth();
    grid.subdivideColumns();
    grid.removeDegenerateColumns();

    mins = grid.at(0, 0);
    maxs = mins;
    for (int i = 0; i < grid.width; ++i)
        for (int j = 0; j < grid.height; ++j)
            for (size_t k = 0; k < 3; ++k) {
                mins[k] = std::min(mins[k], grid.at(i, j)[k]);
                maxs[k] = std::max(maxs[k], grid.at(i, j)[k]);
            }
    Builder(*this, sizes).build(grid);
    for (size_t k = 0; k < 3; ++k) {
        mins[k] -= 1;
        maxs[k] += 1;
    }
    return !facets.empty();
}

} // namespace reluva::idtech3
