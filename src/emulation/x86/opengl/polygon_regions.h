// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Polygons of any shape cut into triangles, for GLU's tessellator.

#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace reluva::x86::gl {

/** A point on a polygon's own plane, y up where its contours go anticlockwise. */
struct PlanePoint {
    double x = 0;
    double y = 0;
};

/**
 * The inside of closed contours, which may cross themselves and one
 * another, by a rule of how many times they wind round a point.
 */
class PolygonRegions {
public:
    /**
     * Where edge a-b, at `t` of the way, crosses edge c-d, at `u`: the
     * number of the point made for it.
     */
    using Crossing = std::function<uint32_t(uint32_t a, uint32_t b, double t, uint32_t c, uint32_t d, double u)>;

    /**
     * Works out the regions of `contours`, by the numbers of `points`, to
     * which each crossing adds one.
     * @param inside Whether a winding number is inside.
     * @return False if `crossing` is needed and null.
     */
    bool build(std::vector<PlanePoint> points, const std::vector<std::vector<uint32_t>> &contours,
               const std::function<bool(int winding)> &inside, const Crossing &crossing);

    /** The boundaries, the inside on their left: anticlockwise ones, and clockwise for the holes. */
    const std::vector<std::vector<uint32_t>> &loops() const { return _loops; }
    /** The inside as anticlockwise triangles between the points; the boundaries' edges have a true flag. */
    struct Triangle {
        std::array<uint32_t, 3> corner;
        std::array<bool, 3> boundary; // from each corner to the next
    };
    std::vector<Triangle> triangles() const;

private:
    struct Edge {
        uint32_t from;
        uint32_t to;
        int winding; // how many contours go along it, less those that go back
    };
    uint32_t merged(uint32_t point) const { return _same[point]; }
    bool split(const Crossing &crossing);
    void trace(const std::function<bool(int)> &inside);
    int windingBeside(const Edge &edge) const;

    std::vector<PlanePoint> _points;
    std::vector<uint32_t> _same; // the first point at each one's place
    std::vector<Edge> _edges;
    std::vector<std::vector<uint32_t>> _loops;
};

} // namespace reluva::x86::gl
