// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/formats/bsp.h"
#include "engines/idtech3/patch_collision.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::idtech3 {

/** A point or direction in the map: x, y, z. */
using Vec3f = std::array<float, 3>;

/** Content flags (the shaders' surfaceparms, as the games use them). */
namespace contents {
constexpr int32_t kSolid = 1;
constexpr int32_t kLava = 8;
constexpr int32_t kSlime = 16;
constexpr int32_t kWater = 32;
constexpr int32_t kFog = 64;
constexpr int32_t kPlayerClip = 0x10000;
constexpr int32_t kMonsterClip = 0x20000;
constexpr int32_t kBody = 0x2000000;
constexpr int32_t kCorpse = 0x4000000;
constexpr int32_t kTrigger = 0x40000000;
} // namespace contents

/** Where a trace stopped, and what stopped it. */
struct TraceResult {
    bool allSolid = false;   // the whole move is inside something solid
    bool startSolid = false; // it starts inside something solid
    float fraction = 1;      // how far it got: 1 = all the way
    Vec3f endPos{};
    Vec3f normal{}; // the plane hit
    float dist = 0;
    int32_t surfaceFlags = 0;
    int32_t contents = 0; // of what was hit
};

/**
 * A map's solid parts for moving things through: a box (or a point) swept
 * along a line is stopped by the brushes it meets, each a convex volume
 * bounded by planes, found through the BSP tree. Brushes count when their
 * contents share a bit with the mask. Curved surfaces (patches) collide
 * too, as the original builds them (PatchShape), found through the same
 * leaves. See docs/engines/idtech3/formats/bsp.md.
 */
class CollisionWorld {
public:
    /** Over `bsp`, which must outlive it; the patches are cut up here. */
    explicit CollisionWorld(const Bsp &bsp);

    /**
     * Sweeps a box from `start` to `end` through a model. Model 0 is the
     * world, others brush entities' (*1, *2...), traced in their own
     * coordinates; a model the map hasn't stops nothing. mins/maxs give the
     * box around the moving point (zeros for a point); with `capsule`
     * (Jedi Outcast's capsule traces), the upright capsule in that box: its
     * radius the box's smaller half-width or half-height, its two spheres'
     * centres the rest of its half-height above and below the middle.
     */
    TraceResult trace(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs, int model,
                      int32_t mask, bool capsule = false) const;
    /** The contents of everything in a model at a point (0 for a model the map hasn't). */
    int32_t pointContents(const Vec3f &point, int model) const;
    /**
     * The same against brush model `model` standing at `origin`, turned by
     * `angles` (pitch, yaw, roll in degrees), as the original's
     * CM_TransformedBoxTrace: the box is moved by its middle (an uneven
     * box made even about it), and the move turned into the model's own
     * axes, but not the box (the original leaves it unturned: turning it
     * would spoil the brushes' bevels); the plane hit is turned back, and
     * the end found along the move in the world. Model 0, the world, is
     * never turned.
     */
    ///@{
    TraceResult transformedTrace(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs, int model,
                                 int32_t mask, const Vec3f &origin, const Vec3f &angles, bool capsule = false) const;
    int32_t transformedPointContents(const Vec3f &point, int model, const Vec3f &origin, const Vec3f &angles) const;
    ///@}
    /**
     * A turn's axes, as Quake III works them out from (pitch, yaw, roll):
     * forward, left and up, a point's coordinates in them its dot
     * products with each.
     */
    static std::array<Vec3f, 3> turnAxes(const Vec3f &angles);
    /** The leaf a point is in, for visibility (-1 for a map without leaves). */
    int leafAt(const Vec3f &point) const;
    /** Adds to `leafs` the leaves a box touches (inside or on their edges). */
    void boxLeafs(const Vec3f &mins, const Vec3f &maxs, std::vector<int> &leafs) const;
    /** The area a leaf is in (-1: none, as solid leaves). */
    int leafArea(int leaf) const {
        return leaf >= 0 && size_t(leaf) < _bsp.leafs.size() ? _bsp.leafs[size_t(leaf)].area : -1;
    }
    /** How many areas the map is cut into (by its area portals). */
    int areaCount() const { return _areaCount; }
    /** A model's bounds, as the map gives them; false for a model it hasn't. */
    bool modelBounds(int model, Vec3f &mins, Vec3f &maxs) const;
    /** How many models the map has, the world (0) among them. */
    int modelCount() const { return int(_bsp.models.size()); }
    /** The map it was made from. */
    const Bsp &bsp() const { return _bsp; }

    /**
     * A box of given contents, for entities that aren't brush models;
     * traced in the same way. Contents 0 stop nothing.
     */
    static TraceResult traceBox(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs,
                                const Vec3f &boxMins, const Vec3f &boxMaxs, int32_t boxContents, bool capsule = false);
    // The same against the capsule in [capsuleMins, capsuleMaxs] (Jedi
    // Outcast's capsule entities and temporary capsule model).
    static TraceResult traceCapsule(const Vec3f &start, const Vec3f &end, const Vec3f &mins, const Vec3f &maxs,
                                    const Vec3f &capsuleMins, const Vec3f &capsuleMaxs, int32_t contents,
                                    bool capsule = false);

private:
    // A sweep from `from` to `to` (the shape's centre) against a box, the
    // shape reaching `extents` along each axis; the end along start-end.
    static TraceResult sweepBox(const Vec3f &start, const Vec3f &end, const Vec3f &from, const Vec3f &to,
                                const Vec3f &extents, const Vec3f &boxMins, const Vec3f &boxMaxs, int32_t boxContents);
    struct Work; // one trace's state
    void traceNode(Work &w, int node) const;
    void traceBrush(Work &w, int brush) const;
    void tracePatch(Work &w, int surface) const;
    int32_t brushContents(int brush) const;
    void buildPatches();

    // Neighbouring facets (as built, along a column of the grid) under one
    // box, and runs of those under another, so a trace skips most of a
    // big curve at once.
    struct FacetGroup {
        Vec3f mins{};
        Vec3f maxs{};
        // facets, or (for the outer level) runs
        size_t first = 0;
        size_t count = 0;
    };
    static constexpr size_t kFacetRun = 16;
    struct PatchCollide {
        int32_t contents = 0;
        int32_t surfaceFlags = 0;
        PatchShape shape;
        size_t firstRun = 0; // in _runs, its facets' indices into shape.facets
        // outer groups, in _groups
        size_t firstGroup = 0;
        size_t numGroups = 0;
    };
    void tracePatchPoint(Work &w, const PatchCollide &pc, const PatchShape::Facet &facet) const;
    void tracePatchBox(Work &w, const PatchCollide &pc, const PatchShape::Facet &facet) const;
    void testInPatch(Work &w, const PatchCollide &pc) const;
    std::vector<FacetGroup> _runs;   // facets, kFacetRun at most each
    std::vector<FacetGroup> _groups; // runs, kFacetRun at most each

    const Bsp &_bsp;
    mutable std::vector<uint32_t> _checked;        // per brush: the trace that last tested it
    mutable std::vector<uint32_t> _checkedPatches; // per surface, likewise
    mutable uint32_t _traceCount = 0;
    int _areaCount = 0;        // the highest area a leaf is in, + 1
    std::vector<int> _patchOf; // per surface: its PatchCollide, -1 none
    std::vector<PatchCollide> _patches;
};

/**
 * Which of a map's areas join up, as the original keeps it: areas meet
 * only through area portals (where doors stand), each closed until the
 * game opens it (as many times as it's opened, less times closed); areas
 * joined through open ones, step by step, are connected.
 */
class AreaPortals {
public:
    /** With every portal closed. */
    explicit AreaPortals(int areaCount);
    /**
     * The portal between two areas opened, or closed again (closing one
     * already closed is ignored); areas out of range
     * are ignored.
     */
    void adjust(int area1, int area2, bool open);
    /** Whether the areas join up (never for -1). */
    bool connected(int area1, int area2) const;
    // How many times each portal is open, area by area (count x count), as
    // a saved game keeps them; setting them floods again. False if there
    // aren't count x count.
    const std::vector<int> &openCounts() const { return _open; }
    bool setOpenCounts(const std::vector<int> &counts);

private:
    void flood();
    int _count = 0;
    std::vector<int> _open;  // _count x _count: times each portal is open
    std::vector<int> _group; // by area: areas with the same are connected
};

} // namespace reluva::idtech3
