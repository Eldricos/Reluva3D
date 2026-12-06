// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The park's land, inside its fence: the world's to start with, more as
// missions are done. See docs/engines/tpw/games/simcoaster/systems/land.md.

#include "engines/tpw/park/park.h"
#include "engines/tpw/park/path_tiles.h"

#include <algorithm>
#include <string>
#include <vector>

namespace reluva::tpw {

namespace {

// hoardings.map: a byte for each of the world's 128 × 128 cells, 0 where
// it's the park's.
constexpr int kHoardingsSide = 128;

} // namespace

void Park::loadLand(const SearchSet &files) {
    _owned.assign(_ground.size(), 1);
    std::vector<uint8_t> data;
    if (files.read(_folder + "/hoardings.map", data) || data.size() != size_t(kHoardingsSide) * kHoardingsSide)
        return;
    // Laid out as the attribute map is: row x, column y.
    for (int x = 0; x < _mapWidth; ++x)
        for (int y = 0; y < _mapHeight; ++y)
            _owned[size_t(y) * size_t(_mapWidth) + size_t(x)] =
                x < kHoardingsSide && y < kHoardingsSide && data[size_t(x) * kHoardingsSide + size_t(y)] == 0;
}

// The clicks are the fence's corners, from a point by the entrance: x 0
// four cells past the entrance's second cell, the eight-cell gap the
// fence leaves (x −8 to 0) about the entrance; y 0 the cell past it. So
// every mission's fence lies along the worlds' walls (inferred).
void Park::growLand(const std::vector<Cell> &clicks) {
    if (clicks.size() < 3 || _fixed.entrance.size() < 2 || _owned.empty())
        return;
    const Cell origin{_fixed.entrance[1].x + 4, _fixed.entrance[0].y + 1};
    _fence.clear();
    for (const Cell &c : clicks)
        _fence.push_back({origin.x + c.x, origin.y + c.y});
    const size_t n = clicks.size();
    for (int x = 0; x < _mapWidth; ++x)
        for (int y = 0; y < _mapHeight; ++y) {
            // A cell's the park's if its middle's inside the fence.
            const float px = float(x - origin.x) + 0.5f;
            const float py = float(y - origin.y) + 0.5f;
            bool inside = false;
            for (size_t i = 0; i < n; ++i) {
                const Cell &a = clicks[i];
                const Cell &b = clicks[(i + 1) % n];
                if ((float(a.y) > py) != (float(b.y) > py) &&
                    px < float(a.x) + (py - float(a.y)) * float(b.x - a.x) / float(b.y - a.y))
                    inside = !inside;
            }
            if (inside)
                _owned[size_t(y) * size_t(_mapWidth) + size_t(x)] = 1;
        }
}

// Each mark's edges, in the shape's own cells (its last row at the first
// cell, a row up y + 1), then turned as the ride is.
std::vector<Park::Edge> Park::hoardingEdges(size_t object) const {
    if (object >= _objects.size() || !awaitsActivation(object))
        return {};
    const PlacedObject &o = _objects[object];
    const Attractions::Attraction *a = _attractions.find(o.id);
    if (!a || a->hoarding.empty())
        return {};
    const int rows = int(a->hoarding.size());
    const int quarters = ((o.angle / 90) % 4 + 4) % 4;
    auto place = [&](int px, int py) {
        for (int t = 0; t < quarters; ++t) {
            const int was = px;
            px = 1 - py;
            py = was;
        }
        return Cell{o.at.x + px, o.at.y + py};
    };
    std::vector<Edge> edges;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < int(a->hoarding[size_t(r)].size()); ++c) {
            const char mark = a->hoarding[size_t(r)][size_t(c)];
            const int x = c;
            const int y = rows - 1 - r;
            const bool top = mark == 'F' || mark == '7' || mark == '^';
            const bool bottom = mark == 'L' || mark == 'J' || mark == '_';
            const bool left = mark == 'F' || mark == 'L' || mark == '[';
            const bool right = mark == '7' || mark == 'J' || mark == ']';
            if (top)
                edges.emplace_back(place(x, y + 1), place(x + 1, y + 1));
            if (bottom)
                edges.emplace_back(place(x, y), place(x + 1, y));
            if (left)
                edges.emplace_back(place(x, y), place(x, y + 1));
            if (right)
                edges.emplace_back(place(x + 1, y), place(x + 1, y + 1));
        }
    return edges;
}

bool Park::pathLaid(const Cell &cell) const {
    if (cell.x < 0 || cell.y < 0 || cell.x >= _mapWidth || cell.y >= _mapHeight)
        return false;
    return _ground[size_t(cell.y) * size_t(_mapWidth) + size_t(cell.x)] == Ground::kPath;
}

// What path meets isn't path, so the corners either side of it stay
// notched: the prebuilt park's save has its cell by a queue's join, and by
// a ride's exit, so.
uint8_t Park::pathAround(const Cell &cell, const std::function<bool(const Cell &)> &pathAt) const {
    auto same = [](const Cell &a, const Cell &b) { return a.x == b.x && a.y == b.y; };
    auto meets = [&](const Cell &next) {
        for (const Queue &q : _queues) {
            if ((q.hasExit && same(q.exit, next)) || (q.kiosk && same(q.entrance, next)))
                return true;
            if (!q.kiosk && q.atPath && !q.cells.empty() && same(q.pathEnd, cell) && same(q.cells.back(), next))
                return true;
        }
        return false;
    };
    struct Side {
        int dx;
        int dy;
        uint8_t bit;
    };
    constexpr std::array<Side, 4> kSides{{{0, -1, kPathN}, {1, 0, kPathE}, {0, 1, kPathS}, {-1, 0, kPathW}}};
    uint8_t around = 0;
    uint8_t path = 0;
    for (const Side &s : kSides) {
        const Cell next{cell.x + s.dx, cell.y + s.dy};
        if (pathAt(next))
            path |= s.bit;
        if (pathAt(next) || meets(next))
            around |= s.bit;
    }
    struct Corner {
        int dx;
        int dy;
        uint8_t bit;
        uint8_t sides;
    };
    constexpr std::array<Corner, 4> kCorners{{{1, -1, kPathNE, kPathN | kPathE},
                                              {1, 1, kPathSE, kPathS | kPathE},
                                              {-1, 1, kPathSW, kPathS | kPathW},
                                              {-1, -1, kPathNW, kPathN | kPathW}}};
    for (const Corner &c : kCorners)
        if ((path & c.sides) == c.sides && pathAt({cell.x + c.dx, cell.y + c.dy}))
            around |= c.bit;
    return around;
}

bool Park::owns(const Cell &cell) const {
    if (cell.x < 0 || cell.y < 0 || cell.x >= _mapWidth || cell.y >= _mapHeight)
        return false;
    return _owned.empty() || _owned[size_t(cell.y) * size_t(_mapWidth) + size_t(cell.x)] != 0;
}

} // namespace reluva::tpw
