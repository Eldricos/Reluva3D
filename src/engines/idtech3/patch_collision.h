// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/idtech3/formats/bsp.h"

#include <array>
#include <vector>

namespace reluva::idtech3 {

/**
 * How big a curved surface's facets may be. Jedi Outcast's engine allows a
 * whole map; Elite Force's cuts each facet from a smaller square (0x40f360
 * in stvoy.exe) and drops one wider than 4096 (0x40e060).
 */
struct PatchSizes {
    float square = 65535; // from the square's middle to each side
    float widest = 65535; // the most a facet may span on any axis
    bool onMap = true;    // a facet must also lie within +-65535
};
inline constexpr PatchSizes kJediOutcastPatches{};
inline constexpr PatchSizes kEliteForcePatches{8192, 4096, false};

/**
 * A curved surface's solid shape as the original builds it when a map
 * loads (0x40dca0): its control points refined into a grid of points on
 * the curve, each grid cell one or two flat facets bounded by planes.
 * See docs/engines/idtech3/formats/bsp.md, "Curved surfaces".
 */
struct PatchShape {
    using Vec3 = std::array<float, 3>;

    /** One bounding plane of a facet. */
    struct Border {
        int plane = -1;
        // The facet lies in front of the plane, so a trace turns it round.
        bool inward = false;
    };
    /** A flat piece of the surface: its plane and the planes around it. */
    struct Facet {
        int surfacePlane = -1;
        int firstBorder = 0; // in borders
        int numBorders = 0;  // the last is the surface plane turned round
        Vec3 mins{};         // its polygon's bounds
        Vec3 maxs{};
    };

    std::vector<BspPlane> planes; // shared by the facets
    std::vector<Facet> facets;
    std::vector<Border> borders;
    Vec3 mins{}; // the grid's bounds, a unit wider
    Vec3 maxs{};

    /**
     * Builds the shape of a patch of `width` x `height` control points
     * (both odd, 3 to 129).
     * @return false if the size is out of range or nothing is left of it.
     */
    bool build(const BspVertex *control, int width, int height, const PatchSizes &sizes = kJediOutcastPatches);
};

} // namespace reluva::idtech3
