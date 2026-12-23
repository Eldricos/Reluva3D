// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/formats/bsp.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::idtech3 {

/**
 * A patch cut as the original's renderer cuts it, for drawing: points on
 * the curve, width x height of them, row by row. Collision cuts its own
 * (PatchShape, collision.cpp).
 *
 * - Each run of three control points (a column of them across the
 *   patch) is halved, again and again, while the curve's midpoint strays
 *   from the line between its ends by more than `error` units on any row;
 *   then the same across the other way.
 * - A middle column that's straight on every row (under 0.1 units) is
 *   left out.
 * - At most 65 points each way.
 * - Normals come from the grid's shape (its neighbouring points), turned
 *   to face the way the map's own normals do.
 */
struct PatchGrid {
    int width = 0;
    int height = 0;
    std::vector<BspVertex> points;
    // The group of patches that must be cut alike so they meet: the
    // centre and size of its bounds, as the map stores them.
    std::array<float, 3> groupOrigin{};
    float groupRadius = 0;
    // Each column's and row's error, by which the original leaves it out
    // when far off (R_SubdividePatchToGrid's tables): 1 over how far the
    // curve strayed from straight where it was cut, or 0, never left out.
    std::vector<float> columnErrors;
    std::vector<float> rowErrors;
};
/** Cuts a patch of width x height control points as PatchGrid says. */
PatchGrid subdividePatch(const BspVertex *control, int width, int height, float error);

/**
 * A curve's rows and columns as the original draws them at a level of
 * detail (`lodError`, from curveLodError): the grid as it keeps it, turned
 * on its side if taller than wide and each row then reversed
 * (R_SubdividePatchToGrid's flip for longer strips, its error tables
 * swapped and the new columns' reversed, jk2mp.exe 0x4737d0); of that, the
 * first and last row and column always, and the rest whose error is no
 * more (RB_SurfaceGrid, 0x493f50).
 */
struct GridDetail {
    bool flipped = false;
    std::vector<int> rows; // kept, in the original's rows
    std::vector<int> cols;
};
/** The rows and columns of `grid` drawn at `lodError`, as GridDetail says. */
GridDetail gridDetail(const PatchGrid &grid, float lodError);
/**
 * The level of detail a view draws a curve with (LodErrorForVolume):
 * `setting` (r_lodCurveError) over how far the curve's group is in front of
 * the eye past its radius, at least 1. Under 0, jk2mp.exe gives 0
 * (`negativeIsZero`, 0x4942e0); jk2sp.exe (1.03's 0x482de0) and Elite Force's
 * (stvoyHM.exe 0x4767f0) divide it all the same.
 */
float curveLodError(const PatchGrid &grid, const std::array<float, 3> &eye, const std::array<float, 3> &forward,
                    float setting, bool negativeIsZero);

/**
 * Closes the cracks between patches of a group: where a patch's edge has
 * a point another's matching edge lacks (both ends of that edge's piece
 * shared, within 0.1 units), a column or row is added to the other
 * through it.
 * @return How many were added.
 */
int stitchPatches(std::vector<PatchGrid> &grids);

/**
 * Every surface's grid (empty for surfaces that aren't patches), cut with
 * `error` and stitched.
 */
std::vector<PatchGrid> buildPatchGrids(const Bsp &bsp, float error);

/**
 * Appends the grid's triangles, wound like the map's polygons (clockwise
 * seen from the side the normals face); `indices` refer to `vertices`.
 */
void triangulateGrid(const PatchGrid &grid, std::vector<BspVertex> &vertices, std::vector<uint32_t> &indices);

} // namespace reluva::idtech3
