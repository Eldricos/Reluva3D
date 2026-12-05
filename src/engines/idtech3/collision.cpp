// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/collision.h"

#include <algorithm>
#include <cmath>

namespace reluva::idtech3 {

namespace {

// Moves stop this far short of what they hit, so the next move doesn't
// start inside it (the original's value).
constexpr float kClipEpsilon = 0.125f;

float dot(const Vec3f &a, const Vec3f &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

// How far a point is in front of a plane, as the original's x87 code works
// it out (0x412843): in double, rounded to a float only at the end. A box
// touching a slanted plane can be a ten-thousandth either side of it, and
// that decides whether it's stuck.
float planeDistance(const Vec3f &point, const Vec3f &n, double dist) {
    return float(double(point[0]) * n[0] + double(point[1]) * n[1] + double(point[2]) * n[2] - dist);
}

// Where a sweep crosses a plane, an eighth short of it going in and past it
// coming out, likewise worked in double; held to the sweep, and compared
// before it's rounded to a float (0x412910).
double enterFraction(float d1, float d2) {
    return std::max((double(d1) - kClipEpsilon) / (double(d1) - d2), 0.0);
}
double leaveFraction(float d1, float d2) {
    return std::min((double(d1) + kClipEpsilon) / (double(d1) - d2), 1.0);
}

// The point a fraction of the way along, in double then a float.
Vec3f along(const Vec3f &start, const Vec3f &end, float fraction) {
    Vec3f p;
    for (size_t i = 0; i < 3; ++i)
        p[i] = float(start[i] + double(fraction) * (double(end[i]) - start[i]));
    return p;
}

// The upright capsule in a box of half-size `extents`: as the original
// makes it, its radius the smaller of the x half-width and the
// half-height, its spheres `offset` above and below the middle.
struct Capsule {
    float radius = 0;
    float offset = 0;
    explicit Capsule(const Vec3f &extents)
        : radius(extents[0] > extents[2] ? extents[2] : extents[0]), offset(extents[2] - radius) {}
    // How far it reaches from its middle along each axis.
    Vec3f reach() const { return {radius, radius, radius + offset}; }
};

} // namespace

// A sweep of a box (or the capsule in it) centred on the line start-end
// (the box made symmetric, the line moved to its centre), and what it hit
// so far.
struct CollisionWorld::Work {
    Vec3f start{};
    Vec3f end{};
    Vec3f extents{}; // half the box's size
    Vec3f centre{};  // the box's centre relative to the traced point
    bool capsule = false;
    bool point = false;      // no size at all
    bool stationary = false; // start and end the same: a test of where it is
    float radius = 0;        // a capsule's
    float sphereOffset = 0;  // its spheres' centres above and below its middle
    int32_t mask = 0;
    TraceResult result;
    uint32_t id = 0;

    // How far the shape reaches beyond its centre along a plane's normal:
    // a capsule its radius, past the sphere nearer the plane.
    double offset(const Vec3f &n) const {
        if (capsule)
            return double(radius) + std::abs(double(n[2])) * sphereOffset;
        return std::abs(double(n[0])) * extents[0] + std::abs(double(n[1])) * extents[1] +
               std::abs(double(n[2])) * extents[2];
    }
};

CollisionWorld::CollisionWorld(const Bsp &bsp)
    : _bsp(bsp), _checked(bsp.brushes.size(), 0), _checkedPatches(bsp.surfaces.size(), 0) {
    for (const BspLeaf &l : _bsp.leafs)
        _areaCount = std::max(_areaCount, l.area + 1);
    buildPatches();
}

void CollisionWorld::buildPatches() {
    _patchOf.assign(_bsp.surfaces.size(), -1);
    for (size_t s = 0; s < _bsp.surfaces.size(); ++s) {
        const BspSurface &surf = _bsp.surfaces[s];
        if (surf.type != SurfaceType::kPatch)
            continue;
        if (surf.shader < 0 || size_t(surf.shader) >= _bsp.shaders.size())
            continue;
        const BspShader &shader = _bsp.shaders[size_t(surf.shader)];
        if (!shader.contentFlags)
            continue;
        PatchCollide pc;
        // Raven's format is Jedi Outcast's; Elite Force reads only Quake III's.
        const PatchSizes &sizes = _bsp.raven ? kJediOutcastPatches : kEliteForcePatches;
        if (!pc.shape.build(&_bsp.vertices[size_t(surf.firstVertex)], surf.patchWidth, surf.patchHeight, sizes))
            continue;
        pc.contents = shader.contentFlags;
        pc.surfaceFlags = shader.surfaceFlags;
        // The facets in runs under boxes, and the runs likewise.
        auto bound = [](FacetGroup &g, const Vec3f &mins, const Vec3f &maxs) {
            for (size_t k = 0; k < 3; ++k) {
                g.mins[k] = std::min(g.mins[k], mins[k]);
                g.maxs[k] = std::max(g.maxs[k], maxs[k]);
            }
        };
        const size_t numFacets = pc.shape.facets.size();
        pc.firstRun = _runs.size();
        for (size_t f = 0; f < numFacets; f += kFacetRun) {
            FacetGroup run{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}, f, std::min(kFacetRun, numFacets - f)};
            for (size_t i = run.first; i < run.first + run.count; ++i)
                bound(run, pc.shape.facets[i].mins, pc.shape.facets[i].maxs);
            _runs.push_back(run);
        }
        pc.firstGroup = _groups.size();
        for (size_t r = pc.firstRun; r < _runs.size(); r += kFacetRun) {
            FacetGroup group{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}, r, std::min(kFacetRun, _runs.size() - r)};
            for (size_t i = group.first; i < group.first + group.count; ++i)
                bound(group, _runs[i].mins, _runs[i].maxs);
            _groups.push_back(group);
        }
        pc.numGroups = _groups.size() - pc.firstGroup;
        _patchOf[s] = int(_patches.size());
        _patches.push_back(std::move(pc));
    }
}

namespace {

// A plane of a facet against the swept shape (0x40f7b0): false if the
// sweep stays in front of it; else the fractions where it enters and
// leaves, with `hit` set if this plane is the one it enters latest by.
bool checkFacetPlane(float d1, float d2, float &enter, float &leave, bool &hit) {
    hit = false;
    if (d1 > 0 && (d2 >= kClipEpsilon || d2 >= d1))
        return false;
    if (d1 <= 0 && d2 <= 0)
        return true;
    if (d1 > d2) {
        const double f = enterFraction(d1, d2);
        if (f > enter) {
            enter = float(f);
            hit = true;
        }
    } else {
        const double f = leaveFraction(d1, d2);
        if (f < leave)
            leave = float(f);
    }
    return true;
}

} // namespace

void CollisionWorld::tracePatchBox(Work &w, const PatchCollide &pc, const PatchShape::Facet &facet) const {
    // The facet as a thin brush: its plane, then its borders turned to face
    // out, each pushed out by the shape (0x40f8f0).
    float enter = -1;
    float leave = 1;
    bool hit = false;
    BspPlane best;
    const auto *planes = pc.shape.planes.data();
    auto check = [&](const BspPlane &p) {
        const float dist = float(p.dist + w.offset(p.normal));
        const bool kept = checkFacetPlane(planeDistance(w.start, p.normal, dist), planeDistance(w.end, p.normal, dist),
                                          enter, leave, hit);
        if (hit)
            best = {p.normal, dist};
        return kept;
    };
    if (!check(planes[facet.surfacePlane]))
        return;
    int hitBorder = -1;
    for (int k = 0; k < facet.numBorders; ++k) {
        const PatchShape::Border &b = pc.shape.borders[size_t(facet.firstBorder + k)];
        const BspPlane &p = planes[b.plane];
        if (!check(b.inward ? BspPlane{{-p.normal[0], -p.normal[1], -p.normal[2]}, -p.dist} : p))
            return;
        if (hit)
            hitBorder = k;
    }
    // Entering by the back of the surface: patches stop only from the front.
    if (hitBorder == facet.numBorders - 1)
        return;
    if (enter < leave && enter >= 0 && enter < w.result.fraction) {
        w.result.fraction = enter;
        w.result.normal = best.normal;
        w.result.dist = best.dist;
    }
}

void CollisionWorld::tracePatchPoint(Work &w, const PatchCollide &pc, const PatchShape::Facet &facet) const {
    // A point crosses the facet's plane from the front where it's behind
    // (or level with) every border at that moment (0x40f4e0). A plane it
    // doesn't cross going forward counts as crossed past any end.
    constexpr float kNever = 131072;
    const auto *planes = pc.shape.planes.data();
    auto crossing = [&](const BspPlane &p, bool &front) {
        const float d1 = planeDistance(w.start, p.normal, p.dist);
        const float d2 = planeDistance(w.end, p.normal, p.dist);
        front = d1 > 0;
        if (d1 == d2)
            return kNever;
        const float f = d1 / (d1 - d2);
        return f <= 0 ? kNever : f;
    };
    const BspPlane &surface = planes[facet.surfacePlane];
    bool front = false;
    const float at = crossing(surface, front);
    if (!front || at > w.result.fraction)
        return;
    for (int k = 0; k < facet.numBorders; ++k) {
        const PatchShape::Border &b = pc.shape.borders[size_t(facet.firstBorder + k)];
        bool borderFront = false;
        const float f = crossing(planes[b.plane], borderFront);
        if (borderFront != b.inward ? f > at : f < at)
            return;
    }
    const float d1 = planeDistance(w.start, surface.normal, surface.dist);
    const float d2 = planeDistance(w.end, surface.normal, surface.dist);
    w.result.fraction = std::max((d1 - kClipEpsilon) / (d1 - d2), 0.0f);
    w.result.normal = surface.normal;
    w.result.dist = surface.dist;
}

void CollisionWorld::testInPatch(Work &w, const PatchCollide &pc) const {
    // A box not moving is in a facet when it straddles the facet's plane
    // and is on the facet's side of, or across, every border (0x40fdf0).
    std::vector<int8_t> sides(pc.shape.planes.size()); // -1 behind, 1 in front, 0 across
    for (size_t i = 0; i < sides.size(); ++i) {
        const BspPlane &p = pc.shape.planes[i];
        const float d = planeDistance(w.start, p.normal, p.dist);
        const float reach = std::abs(p.normal[0]) * w.extents[0] + std::abs(p.normal[1]) * w.extents[1] +
                            std::abs(p.normal[2]) * w.extents[2];
        sides[i] = d < -reach ? -1 : d > reach ? 1 : 0;
    }
    for (const PatchShape::Facet &facet : pc.shape.facets) {
        if (sides[size_t(facet.surfacePlane)] != 0)
            continue;
        bool inside = true;
        for (int k = 0; k < facet.numBorders && inside; ++k) {
            const PatchShape::Border &b = pc.shape.borders[size_t(facet.firstBorder + k)];
            const int side = sides[size_t(b.plane)];
            inside = side == 0 || side == (b.inward ? 1 : -1);
        }
        if (inside) {
            w.result.startSolid = true;
            w.result.allSolid = true;
            w.result.fraction = 0;
            w.result.contents = pc.contents;
            return;
        }
    }
}

void CollisionWorld::tracePatch(Work &w, int surface) const {
    const int index = _patchOf[size_t(surface)];
    if (index < 0)
        return;
    const PatchCollide &pc = _patches[size_t(index)];
    if (!(pc.contents & w.mask))
        return;
    // The swept shape's bounds, to skip what it can't reach.
    Vec3f lo{};
    Vec3f hi{};
    for (size_t i = 0; i < 3; ++i) {
        lo[i] = std::min(w.start[i], w.end[i]) - w.extents[i] - 1;
        hi[i] = std::max(w.start[i], w.end[i]) + w.extents[i] + 1;
    }
    auto apart = [&](const Vec3f &mins, const Vec3f &maxs) {
        for (size_t i = 0; i < 3; ++i)
            if (mins[i] > hi[i] || maxs[i] < lo[i])
                return true;
        return false;
    };
    if (apart(pc.shape.mins, pc.shape.maxs))
        return;
    if (w.stationary) {
        testInPatch(w, pc);
        return;
    }
    const float before = w.result.fraction;
    for (size_t g = pc.firstGroup; g < pc.firstGroup + pc.numGroups; ++g) {
        const FacetGroup &group = _groups[g];
        if (apart(group.mins, group.maxs))
            continue;
        for (size_t r = group.first; r < group.first + group.count; ++r) {
            const FacetGroup &run = _runs[r];
            if (apart(run.mins, run.maxs))
                continue;
            for (size_t f = run.first; f < run.first + run.count; ++f) {
                const PatchShape::Facet &facet = pc.shape.facets[f];
                if (apart(facet.mins, facet.maxs))
                    continue;
                if (w.point)
                    tracePatchPoint(w, pc, facet);
                else
                    tracePatchBox(w, pc, facet);
            }
        }
    }
    if (w.result.fraction < before) {
        w.result.surfaceFlags = pc.surfaceFlags;
        w.result.contents = pc.contents;
    }
}

int32_t CollisionWorld::brushContents(int brush) const {
    const int shader = _bsp.brushes[size_t(brush)].shader;
    return shader >= 0 && size_t(shader) < _bsp.shaders.size() ? _bsp.shaders[size_t(shader)].contentFlags : 0;
}

void CollisionWorld::traceBrush(Work &w, int brush) const {
    const BspBrush &b = _bsp.brushes[size_t(brush)];
    if (b.numSides <= 0 || !(brushContents(brush) & w.mask))
        return;
    // Clip the line against each side's plane, pushed out by the box:
    // the line is inside the brush between the last plane it enters
    // and the first it leaves.
    float enter = -1;
    float leave = 1;
    const BspBrushSide *hitSide = nullptr;
    bool startsOut = false;
    bool endsOut = false;
    for (int s = 0; s < b.numSides; ++s) {
        const BspBrushSide &side = _bsp.brushSides[size_t(b.firstSide + s)];
        const BspPlane &p = _bsp.planes[size_t(side.plane)];
        const double dist = p.dist + w.offset(p.normal);
        const float d1 = planeDistance(w.start, p.normal, dist);
        const float d2 = planeDistance(w.end, p.normal, dist);
        startsOut |= d1 > 0;
        endsOut |= d2 > 0;
        // Wholly in front of this plane: outside the brush.
        if (d1 > 0 && (d2 >= kClipEpsilon || d2 >= d1))
            return;
        if (d1 <= 0 && d2 <= 0)
            continue;
        if (d1 > d2) { // entering
            const double f = enterFraction(d1, d2);
            if (f > enter) {
                enter = float(f);
                hitSide = &side;
            }
        } else { // leaving
            const double f = leaveFraction(d1, d2);
            if (f < leave)
                leave = float(f);
        }
    }
    if (!startsOut) {
        w.result.startSolid = true;
        if (!endsOut) {
            w.result.allSolid = true;
            w.result.fraction = 0;
            w.result.contents = brushContents(brush);
        }
        return;
    }
    if (enter < leave && enter > -1 && enter < w.result.fraction && hitSide) {
        const BspPlane &p = _bsp.planes[size_t(hitSide->plane)];
        w.result.fraction = std::max(enter, 0.0f);
        w.result.normal = p.normal;
        w.result.dist = p.dist;
        const int shader = hitSide->shader >= 0 ? hitSide->shader : b.shader;
        w.result.surfaceFlags =
            shader >= 0 && size_t(shader) < _bsp.shaders.size() ? _bsp.shaders[size_t(shader)].surfaceFlags : 0;
        w.result.contents = brushContents(brush);
    }
}

void CollisionWorld::traceNode(Work &w, int node) const {
    while (node >= 0) {
        const BspNode &n = _bsp.nodes[size_t(node)];
        const BspPlane &p = _bsp.planes[size_t(n.plane)];
        const float offset = float(w.offset(p.normal)) + 1; // a little more, for the clip epsilon
        const float d1 = dot(w.start, p.normal) - p.dist;
        const float d2 = dot(w.end, p.normal) - p.dist;
        if (d1 >= offset && d2 >= offset) {
            node = n.children[0];
        } else if (d1 < -offset && d2 < -offset) {
            node = n.children[1];
        } else {
            // The swept box crosses the plane: both sides.
            traceNode(w, n.children[0]);
            if (w.result.allSolid)
                return;
            node = n.children[1];
        }
    }
    const BspLeaf &leaf = _bsp.leafs[size_t(-1 - node)];
    for (int i = 0; i < leaf.numLeafBrushes; ++i) {
        const int brush = _bsp.leafBrushes[size_t(leaf.firstLeafBrush + i)];
        if (_checked[size_t(brush)] == w.id)
            continue; // already tested from another leaf
        _checked[size_t(brush)] = w.id;
        traceBrush(w, brush);
        if (w.result.allSolid)
            return;
    }
    if (_patches.empty())
        return;
    for (int i = 0; i < leaf.numLeafSurfaces; ++i) {
        const int surface = _bsp.leafSurfaces[size_t(leaf.firstLeafSurface + i)];
        if (surface < 0 || size_t(surface) >= _patchOf.size() || _patchOf[size_t(surface)] < 0 ||
            _checkedPatches[size_t(surface)] == w.id)
            continue;
        _checkedPatches[size_t(surface)] = w.id;
        tracePatch(w, surface);
        if (w.result.allSolid)
            return;
    }
}

TraceResult CollisionWorld::trace(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs, int model,
                                  int32_t mask, bool capsule) const {
    Work w;
    for (int i = 0; i < 3; ++i) {
        w.centre[size_t(i)] = (mins[size_t(i)] + maxs[size_t(i)]) * 0.5f;
        w.extents[size_t(i)] = (maxs[size_t(i)] - mins[size_t(i)]) * 0.5f;
        w.start[size_t(i)] = start[size_t(i)] + w.centre[size_t(i)];
        w.end[size_t(i)] = end[size_t(i)] + w.centre[size_t(i)];
    }
    if (capsule) {
        const Capsule c(w.extents);
        w.capsule = true;
        w.radius = c.radius;
        w.sphereOffset = c.offset;
    }
    w.point = mins == Vec3f{} && maxs == Vec3f{};
    w.stationary = start == end;
    w.mask = mask;
    w.id = ++_traceCount;
    if (w.id == 0) { // wrapped: forget what was tested
        std::fill(_checked.begin(), _checked.end(), 0);
        std::fill(_checkedPatches.begin(), _checkedPatches.end(), 0);
        w.id = ++_traceCount;
    }
    if (model >= 0 && size_t(model) < _bsp.models.size()) {
        if (model == 0 && !_bsp.nodes.empty()) {
            traceNode(w, 0);
        } else {
            const BspModel &m = _bsp.models[size_t(model)];
            for (int i = 0; i < m.numBrushes && !w.result.allSolid; ++i)
                traceBrush(w, m.firstBrush + i);
            for (int i = 0; i < m.numSurfaces && !w.result.allSolid; ++i)
                if (const int surface = m.firstSurface + i; surface >= 0 && size_t(surface) < _patchOf.size())
                    tracePatch(w, surface);
        }
    }
    TraceResult r = w.result;
    r.endPos = along(start, end, r.fraction);
    return r;
}

TraceResult CollisionWorld::traceBox(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs,
                                     const Vec3f &boxMins, const Vec3f &boxMaxs, int32_t boxContents, bool capsule) {
    Vec3f from{};
    Vec3f to{};
    Vec3f extents{};
    for (int i = 0; i < 3; ++i) {
        const float centre = (mins[size_t(i)] + maxs[size_t(i)]) * 0.5f;
        extents[size_t(i)] = (maxs[size_t(i)] - mins[size_t(i)]) * 0.5f;
        from[size_t(i)] = start[size_t(i)] + centre;
        to[size_t(i)] = end[size_t(i)] + centre;
    }
    return sweepBox(start, end, from, to, capsule ? Capsule(extents).reach() : extents, boxMins, boxMaxs, boxContents);
}

TraceResult CollisionWorld::sweepBox(const Vec3f &start, const Vec3f &end, const Vec3f &from, const Vec3f &to,
                                     const Vec3f &extents, const Vec3f &boxMins, const Vec3f &boxMaxs,
                                     int32_t boxContents) {
    // The box as a brush of six axial planes (+x, -x, +y, -y, +z, -z),
    // clipped as traceBrush does, with nothing built: each plane's
    // normal picks out one coordinate, and the moving shape reaches so far
    // along it (its half size, or a capsule's reach).
    TraceResult r;
    auto finish = [&] {
        r.endPos = along(start, end, r.fraction);
        return r;
    };
    if (boxContents == 0) // nothing to hit
        return finish();
    float enter = -1;
    float leave = 1;
    int hitPlane = -1; // axis * 2, + 1 for the low side
    bool startsOut = false;
    bool endsOut = false;
    for (int plane = 0; plane < 6; ++plane) {
        const int axis = plane / 2;
        const bool low = plane & 1;
        const float planeDist = low ? -boxMins[size_t(axis)] : boxMaxs[size_t(axis)];
        const float dist = planeDist + extents[size_t(axis)];
        const float d1 = (low ? -from[size_t(axis)] : from[size_t(axis)]) - dist;
        const float d2 = (low ? -to[size_t(axis)] : to[size_t(axis)]) - dist;
        startsOut |= d1 > 0;
        endsOut |= d2 > 0;
        if (d1 > 0 && (d2 >= kClipEpsilon || d2 >= d1))
            return finish();
        if (d1 <= 0 && d2 <= 0)
            continue;
        if (d1 > d2) {
            const float f = (d1 - kClipEpsilon) / (d1 - d2);
            if (f > enter) {
                enter = f;
                hitPlane = plane;
            }
        } else {
            leave = std::min(leave, (d1 + kClipEpsilon) / (d1 - d2));
        }
    }
    if (!startsOut) {
        r.startSolid = true;
        if (!endsOut) {
            r.allSolid = true;
            r.fraction = 0;
            r.contents = boxContents;
        }
        return finish();
    }
    if (enter < leave && enter > -1 && enter < r.fraction && hitPlane >= 0) {
        const int axis = hitPlane / 2;
        const bool low = hitPlane & 1;
        r.fraction = std::max(enter, 0.0f);
        r.normal = Vec3f{};
        r.normal[size_t(axis)] = low ? -1.0f : 1.0f;
        r.dist = low ? -boxMins[size_t(axis)] : boxMaxs[size_t(axis)];
        r.surfaceFlags = 0;
        r.contents = boxContents;
    }
    return finish();
}

TraceResult CollisionWorld::traceCapsule(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs,
                                         const Vec3f &capsuleMins, const Vec3f &capsuleMaxs, int32_t contents,
                                         bool capsule) {
    Vec3f from{};
    Vec3f to{};
    Vec3f extents{};
    Vec3f middle{};
    Vec3f targetExtents{};
    for (size_t i = 0; i < 3; ++i) {
        const float centre = (mins[i] + maxs[i]) * 0.5f;
        extents[i] = (maxs[i] - mins[i]) * 0.5f;
        from[i] = start[i] + centre;
        to[i] = end[i] + centre;
        middle[i] = (capsuleMins[i] + capsuleMaxs[i]) * 0.5f;
        targetExtents[i] = (capsuleMaxs[i] - capsuleMins[i]) * 0.5f;
    }
    const Capsule target(targetExtents);
    if (!capsule) {
        // A box against a capsule: as the original, the other way round
        // (the capsule's shape swept through the box, set where the capsule
        // is), which meets at the same places.
        Vec3f lo{};
        Vec3f hi{};
        for (size_t i = 0; i < 3; ++i) {
            lo[i] = middle[i] - extents[i];
            hi[i] = middle[i] + extents[i];
        }
        return sweepBox(start, end, from, to, target.reach(), lo, hi, contents);
    }
    // Two upright capsules meet where the moving one's middle comes within
    // their radii added of the segment between the target's spheres
    // stretched by the mover's.
    const Capsule mover(extents);
    const float radius = mover.radius + target.radius;
    const float half = mover.offset + target.offset;
    TraceResult r;
    auto finish = [&] {
        r.endPos = along(start, end, r.fraction);
        return r;
    };
    if (contents == 0)
        return finish();
    // The point on the segment nearest p, and how far p is from it.
    auto nearest = [&](const Vec3f &p) {
        Vec3f q = middle;
        q[2] = std::clamp(p[2], middle[2] - half, middle[2] + half);
        return q;
    };
    auto distance = [&](const Vec3f &p) {
        const Vec3f q = nearest(p);
        const Vec3f d{p[0] - q[0], p[1] - q[1], p[2] - q[2]};
        return std::sqrt(dot(d, d));
    };
    if (distance(from) <= radius) {
        r.startSolid = true;
        if (distance(to) <= radius) {
            r.allSolid = true;
            r.fraction = 0;
            r.contents = contents;
        }
        return finish();
    }
    const Vec3f move{to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    float best = 2;
    // The first t from 0 to 1 at which |a + t b|^2 = radius^2, if any.
    auto entry = [&](float ax, float ay, float az, float bx, float by, float bz) {
        const float qa = bx * bx + by * by + bz * bz;
        const float qb = 2 * (ax * bx + ay * by + az * bz);
        const float qc = ax * ax + ay * ay + az * az - radius * radius;
        if (qa <= 0)
            return 2.0f;
        const float disc = qb * qb - 4 * qa * qc;
        if (disc < 0)
            return 2.0f;
        const float t = (-qb - std::sqrt(disc)) / (2 * qa);
        return t >= 0 && t <= 1 ? t : 2.0f;
    };
    // The side: the upright cylinder between the spheres.
    if (const float t = entry(from[0] - middle[0], from[1] - middle[1], 0, move[0], move[1], 0); t <= 1) {
        const float z = from[2] + t * move[2];
        if (z >= middle[2] - half && z <= middle[2] + half)
            best = t;
    }
    // The ends: a sphere about each end of the segment.
    for (const float sign : {1.0f, -1.0f}) {
        const float cz = middle[2] + sign * half;
        const float t = entry(from[0] - middle[0], from[1] - middle[1], from[2] - cz, move[0], move[1], move[2]);
        if (t <= 1 && (from[2] + t * move[2] - cz) * sign >= 0)
            best = std::min(best, t);
    }
    if (best > 1)
        return finish();
    // Stopped a little short, as the planes' clip margin stops a box.
    const float length = std::sqrt(dot(move, move));
    r.fraction = std::max(0.0f, best - (length > 0 ? kClipEpsilon / length : 0));
    Vec3f hit{};
    for (size_t i = 0; i < 3; ++i)
        hit[i] = from[i] + best * move[i];
    const Vec3f q = nearest(hit);
    Vec3f n{hit[0] - q[0], hit[1] - q[1], hit[2] - q[2]};
    const float len = std::sqrt(dot(n, n));
    if (len > 0)
        for (float &c : n)
            c /= len;
    r.normal = n;
    r.dist = dot(n, q) + target.radius;
    r.contents = contents;
    return finish();
}

int CollisionWorld::leafAt(const Vec3f &point) const {
    if (_bsp.nodes.empty())
        return _bsp.leafs.empty() ? -1 : 0;
    int node = 0;
    while (node >= 0) {
        const BspNode &n = _bsp.nodes[size_t(node)];
        const BspPlane &p = _bsp.planes[size_t(n.plane)];
        node = n.children[dot(point, p.normal) - p.dist >= 0 ? 0 : 1];
    }
    return -1 - node;
}

void CollisionWorld::boxLeafs(const Vec3f &mins, const Vec3f &maxs, std::vector<int> &leafs) const {
    if (_bsp.nodes.empty()) {
        if (!_bsp.leafs.empty())
            leafs.push_back(0);
        return;
    }
    std::vector<int> stack{0};
    while (!stack.empty()) {
        const int node = stack.back();
        stack.pop_back();
        if (node < 0) {
            leafs.push_back(-1 - node);
            continue;
        }
        const BspNode &n = _bsp.nodes[size_t(node)];
        const BspPlane &p = _bsp.planes[size_t(n.plane)];
        // The box's nearest and farthest corners from the plane.
        float lo = -p.dist;
        float hi = -p.dist;
        for (size_t k = 0; k < 3; ++k) {
            lo += p.normal[k] * (p.normal[k] >= 0 ? mins[k] : maxs[k]);
            hi += p.normal[k] * (p.normal[k] >= 0 ? maxs[k] : mins[k]);
        }
        if (hi >= 0)
            stack.push_back(n.children[0]);
        if (lo < 0)
            stack.push_back(n.children[1]);
    }
}

AreaPortals::AreaPortals(int areaCount)
    : _count(std::max(areaCount, 0)), _open(size_t(_count) * size_t(_count), 0), _group(size_t(_count), 0) {
    flood();
}

void AreaPortals::adjust(int area1, int area2, bool open) {
    if (area1 < 0 || area2 < 0 || area1 >= _count || area2 >= _count)
        return;
    int &a = _open[size_t(area1) * size_t(_count) + size_t(area2)];
    int &b = _open[size_t(area2) * size_t(_count) + size_t(area1)];
    if (open) {
        ++a;
        ++b;
    } else if (a > 0) { // the original stops on closing a closed one
        --a;
        --b;
    }
    flood();
}

bool AreaPortals::setOpenCounts(const std::vector<int> &counts) {
    if (counts.size() != _open.size())
        return false;
    _open = counts;
    flood();
    return true;
}

bool AreaPortals::connected(int area1, int area2) const {
    if (area1 < 0 || area2 < 0 || area1 >= _count || area2 >= _count)
        return false;
    return _group[size_t(area1)] == _group[size_t(area2)];
}

void AreaPortals::flood() {
    std::fill(_group.begin(), _group.end(), -1);
    for (int start = 0; start < _count; ++start) {
        if (_group[size_t(start)] >= 0)
            continue;
        std::vector<int> stack{start};
        _group[size_t(start)] = start;
        while (!stack.empty()) {
            const int area = stack.back();
            stack.pop_back();
            for (int other = 0; other < _count; ++other)
                if (_group[size_t(other)] < 0 && _open[size_t(area) * size_t(_count) + size_t(other)] > 0) {
                    _group[size_t(other)] = start;
                    stack.push_back(other);
                }
        }
    }
}

std::array<Vec3f, 3> CollisionWorld::turnAxes(const Vec3f &angles) {
    constexpr float kRad = 3.14159265358979f / 180;
    const float sp = std::sin(angles[0] * kRad);
    const float cp = std::cos(angles[0] * kRad);
    const float sy = std::sin(angles[1] * kRad);
    const float cy = std::cos(angles[1] * kRad);
    const float sr = std::sin(angles[2] * kRad);
    const float cr = std::cos(angles[2] * kRad);
    const Vec3f forward{cp * cy, cp * sy, -sp};
    const Vec3f left{sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, sr * cp};
    const Vec3f up{cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp};
    return {forward, left, up};
}

namespace {

bool turned(const Vec3f &angles) {
    return angles[0] != 0 || angles[1] != 0 || angles[2] != 0;
}

Vec3f intoAxes(const std::array<Vec3f, 3> &axes, const Vec3f &v) {
    Vec3f out{};
    for (size_t r = 0; r < 3; ++r)
        out[r] = axes[r][0] * v[0] + axes[r][1] * v[1] + axes[r][2] * v[2];
    return out;
}

Vec3f outOfAxes(const std::array<Vec3f, 3> &axes, const Vec3f &v) {
    Vec3f out{};
    for (size_t k = 0; k < 3; ++k)
        out[k] = axes[0][k] * v[0] + axes[1][k] * v[1] + axes[2][k] * v[2];
    return out;
}

} // namespace

TraceResult CollisionWorld::transformedTrace(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs,
                                             int model, int32_t mask, const Vec3f &origin, const Vec3f &angles,
                                             bool capsule) const {
    Vec3f half{};
    Vec3f a{};
    Vec3f b{};
    for (size_t k = 0; k < 3; ++k) {
        const float middle = (mins[k] + maxs[k]) * 0.5f;
        half[k] = maxs[k] - middle;
        a[k] = start[k] + middle - origin[k];
        b[k] = end[k] + middle - origin[k];
    }
    const bool turn = model != 0 && turned(angles);
    std::array<Vec3f, 3> axes{};
    if (turn) {
        axes = turnAxes(angles);
        a = intoAxes(axes, a);
        b = intoAxes(axes, b);
    }
    const Vec3f negHalf{-half[0], -half[1], -half[2]};
    TraceResult t = trace(a, b, negHalf, half, model, mask, capsule);
    if (turn && t.fraction < 1)
        t.normal = outOfAxes(axes, t.normal);
    t.endPos = along(start, end, t.fraction);
    return t;
}

int32_t CollisionWorld::transformedPointContents(const Vec3f &point, int model, const Vec3f &origin,
                                                 const Vec3f &angles) const {
    Vec3f p{point[0] - origin[0], point[1] - origin[1], point[2] - origin[2]};
    if (model != 0 && turned(angles))
        p = intoAxes(turnAxes(angles), p);
    return pointContents(p, model);
}

int32_t CollisionWorld::pointContents(const Vec3f &point, int model) const {
    auto inside = [&](int brush) {
        const BspBrush &b = _bsp.brushes[size_t(brush)];
        for (int s = 0; s < b.numSides; ++s) {
            const BspPlane &p = _bsp.planes[size_t(_bsp.brushSides[size_t(b.firstSide + s)].plane)];
            if (dot(point, p.normal) - p.dist > 0)
                return false;
        }
        return b.numSides > 0;
    };
    int32_t result = 0;
    if (model < 0 || size_t(model) >= _bsp.models.size())
        return 0;
    if (model == 0 && !_bsp.nodes.empty()) {
        const int leaf = leafAt(point);
        if (leaf < 0)
            return 0;
        const BspLeaf &l = _bsp.leafs[size_t(leaf)];
        for (int i = 0; i < l.numLeafBrushes; ++i) {
            const int brush = _bsp.leafBrushes[size_t(l.firstLeafBrush + i)];
            if (inside(brush))
                result |= brushContents(brush);
        }
    } else {
        const BspModel &m = _bsp.models[size_t(model)];
        for (int i = 0; i < m.numBrushes; ++i)
            if (inside(m.firstBrush + i))
                result |= brushContents(m.firstBrush + i);
    }
    return result;
}

bool CollisionWorld::modelBounds(int model, Vec3f &mins, Vec3f &maxs) const {
    if (model < 0 || size_t(model) >= _bsp.models.size())
        return false;
    mins = _bsp.models[size_t(model)].mins;
    maxs = _bsp.models[size_t(model)].maxs;
    return true;
}

} // namespace reluva::idtech3
