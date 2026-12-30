// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/paths.h"

#include <cmath>
#include <limits>

namespace reluva::odyssey {

namespace {

float distance(const PathPoints::Place &a, const PathPoints::Place &b) {
    const float x = b[0] - a[0];
    const float y = b[1] - a[1];
    return std::sqrt(x * x + y * y);
}

} // namespace

void PathPoints::read(const GFFStruct &root) {
    _points.clear();
    _next.clear();
    const std::vector<GFFStruct> &points = root.getList("Path_Points");
    const std::vector<GFFStruct> &joins = root.getList("Path_Conections");
    for (const GFFStruct &p : points) {
        _points.push_back({p.getFloat("X"), p.getFloat("Y")});
        std::vector<uint32_t> &next = _next.emplace_back();
        const uint64_t first = p.getInt("First_Conection");
        const uint64_t count = p.getInt("Conections");
        for (uint64_t j = first; j < first + count && j < joins.size(); ++j)
            if (const uint64_t to = joins[size_t(j)].getInt("Destination"); to < points.size())
                next.push_back(uint32_t(to));
    }
}

// Shortest along the joins, by distance, starting at every point in sight
// of `from` at once; the points are few (77 in end_m01aa), so the nearest
// left is found by looking at each, ties to the lowest point.
std::vector<PathPoints::Place> PathPoints::plan(const Place &from, const Place &to, const Clear &clear) const {
    if (clear(from, to))
        return {to};
    const size_t n = _points.size();
    constexpr float kNone = std::numeric_limits<float>::infinity();
    std::vector<float> best(n, kNone);
    std::vector<size_t> came(n, n);
    std::vector<bool> done(n, false);
    for (size_t i = 0; i < n; ++i)
        if (clear(from, _points[i]))
            best[i] = distance(from, _points[i]);
    size_t end = n;
    float endCost = kNone;
    for (;;) {
        size_t at = n;
        for (size_t i = 0; i < n; ++i)
            if (!done[i] && best[i] < kNone && (at == n || best[i] < best[at]))
                at = i;
        if (at == n || best[at] >= endCost)
            break;
        done[at] = true;
        if (const float cost = best[at] + distance(_points[at], to); cost < endCost && clear(_points[at], to)) {
            end = at;
            endCost = cost;
        }
        for (const uint32_t j : _next[at])
            if (const float cost = best[at] + distance(_points[at], _points[j]); !done[j] && cost < best[j]) {
                best[j] = cost;
                came[j] = at;
            }
    }
    if (end == n)
        return {};
    std::vector<Place> way{to};
    for (size_t i = end; i != n; i = came[i])
        way.insert(way.begin(), _points[i]);
    return way;
}

} // namespace reluva::odyssey
