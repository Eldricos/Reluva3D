// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// An area's path points, from its PTH: places on the floor joined where
// one can be run to straight from the other, for finding a way round
// what's between a creature and where it's going.

#include "engines/odyssey/formats/gff.h"

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::odyssey {

/** An area's path points and the ways between them. */
class PathPoints {
public:
    using Place = std::array<float, 2>;
    /** Whether one can run straight from the first place to the second. */
    using Clear = std::function<bool(const Place &, const Place &)>;

    /**
     * Reads a PTH's root: Path_Points, each with X, Y and its run of
     * Conections from First_Conection in Path_Conections, each a
     * Destination. A connection to no point is left out.
     */
    void read(const GFFStruct &root);
    const std::vector<Place> &points() const { return _points; }
    /** The points point `i` is joined to. */
    const std::vector<uint32_t> &next(size_t i) const { return _next[i]; }

    /**
     * The places to run through from `from` to `to`, `to` last: `to`
     * alone if the way is clear; else through the points, from one in
     * clear sight of `from` to one in clear sight of `to`, the shortest
     * way along their joins. Empty if there's no way by the points.
     */
    std::vector<Place> plan(const Place &from, const Place &to, const Clear &clear) const;

private:
    std::vector<Place> _points;
    std::vector<std::vector<uint32_t>> _next;
};

} // namespace reluva::odyssey
