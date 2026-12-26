// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/world/level.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata {

void Level::forgetBuilt() {
    for (Sector &s : sectors)
        s.walls = {};
    _grid = {};
    _seen = {};
}

void Level::rebuild() {
    for (Sector &s : sectors) {
        s.walls.clear();
        s.bounds = Box();
    }
    _bounds = Box();
    for (const Vec2 &v : vertices)
        _bounds.add(v);
    for (size_t i = 0; i < walls.size(); ++i) {
        const Wall &w = walls[i];
        for (int s : {w.front, w.back}) {
            if (s < 0 || s >= int(sectors.size()))
                continue;
            Sector &sector = sectors[size_t(s)];
            // A wall with this sector on both sides is listed once.
            if (!sector.walls.empty() && sector.walls.back() == int(i))
                continue;
            sector.walls.push_back(int(i));
            sector.bounds.add(start(w));
            sector.bounds.add(end(w));
        }
    }

    _grid.clear();
    _gridW = _gridH = 0;
    if (_bounds.empty())
        return;
    // Corners past the limit (an editor's slip; map files refuse them) share the edge cells.
    const Vec2 low{std::max(_bounds.min.x, -kMaxCoordinate), std::max(_bounds.min.y, -kMaxCoordinate)};
    const Vec2 high{std::min(_bounds.max.x, kMaxCoordinate), std::min(_bounds.max.y, kMaxCoordinate)};
    _gridOrigin = low - Vec2{1, 1};
    _gridW = std::max(1, int((high.x - _gridOrigin.x) / kCell) + 1);
    _gridH = std::max(1, int((high.y - _gridOrigin.y) / kCell) + 1);
    _grid.assign(size_t(_gridW) * size_t(_gridH), {});
    for (size_t i = 0; i < walls.size(); ++i) {
        const Vec2 a = start(walls[i]) - _gridOrigin;
        const Vec2 b = end(walls[i]) - _gridOrigin;
        // Every cell of the wall's box: a few more than it crosses, which
        // wallsNear's callers test anyway.
        const int x0 = std::clamp(int(std::min(a.x, b.x) / kCell), 0, _gridW - 1);
        const int x1 = std::clamp(int(std::max(a.x, b.x) / kCell), 0, _gridW - 1);
        const int y0 = std::clamp(int(std::min(a.y, b.y) / kCell), 0, _gridH - 1);
        const int y1 = std::clamp(int(std::max(a.y, b.y) / kCell), 0, _gridH - 1);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                _grid[size_t(y) * size_t(_gridW) + size_t(x)].push_back(int(i));
    }
    _seen.assign(walls.size(), 0);
    _seenStamp = 0;
}

bool Level::insideSector(int s, Vec2 p) const {
    if (s < 0 || s >= int(sectors.size()))
        return false;
    const Sector &sector = sectors[size_t(s)];
    if (!sector.bounds.contains(p))
        return false;
    // Even-odd: a crossing for each wall to the right of p at its height.
    bool inside = false;
    for (int wi : sector.walls) {
        const Wall &w = walls[size_t(wi)];
        if (w.front == w.back)
            continue;
        const Vec2 a = start(w);
        const Vec2 b = end(w);
        if ((a.y > p.y) != (b.y > p.y)) {
            const float x = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
            if (x > p.x)
                inside = !inside;
        }
    }
    return inside;
}

int Level::sectorAt(Vec2 p, int hint) const {
    if (hint >= 0 && hint < int(sectors.size())) {
        if (insideSector(hint, p))
            return hint;
        for (int wi : sectors[size_t(hint)].walls) {
            const int other = walls[size_t(wi)].other(hint);
            if (other != kNone && insideSector(other, p))
                return other;
        }
    }
    // A sector inside another (a raised platform in a room) is inside it
    // by its bounds too, but its walls make a hole in the outer one, so at
    // most one sector holds p when the map is whole.
    for (int s = 0; s < int(sectors.size()); ++s)
        if (insideSector(s, p))
            return s;
    return kNone;
}

void Level::wallsNear(Vec2 p, float radius, std::vector<int> &out) const {
    out.clear();
    if (_grid.empty())
        return;
    if (_seen.size() != walls.size())
        _seen.assign(walls.size(), 0);
    if (++_seenStamp == 0) {
        std::fill(_seen.begin(), _seen.end(), 0);
        _seenStamp = 1;
    }
    const Vec2 q = p - _gridOrigin;
    const int x0 = std::clamp(int(std::floor((q.x - radius) / kCell)), 0, _gridW - 1);
    const int x1 = std::clamp(int(std::floor((q.x + radius) / kCell)), 0, _gridW - 1);
    const int y0 = std::clamp(int(std::floor((q.y - radius) / kCell)), 0, _gridH - 1);
    const int y1 = std::clamp(int(std::floor((q.y + radius) / kCell)), 0, _gridH - 1);
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            for (int wi : _grid[size_t(y) * size_t(_gridW) + size_t(x)])
                if (_seen[size_t(wi)] != _seenStamp) {
                    _seen[size_t(wi)] = _seenStamp;
                    out.push_back(wi);
                }
}

void Level::wallsAlong(Vec2 a, Vec2 b, std::vector<int> &out) const {
    out.clear();
    if (_grid.empty())
        return;
    if (_seen.size() != walls.size())
        _seen.assign(walls.size(), 0);
    if (++_seenStamp == 0) {
        std::fill(_seen.begin(), _seen.end(), 0);
        _seenStamp = 1;
    }
    // Every cell the segment passes through, in order, stepping a cell at
    // a time across whichever cell edge is nearer.
    const Vec2 p = (a - _gridOrigin) * (1 / kCell);
    const Vec2 d = (b - _gridOrigin) * (1 / kCell) - p;
    int x = int(std::floor(p.x));
    int y = int(std::floor(p.y));
    const int stepX = d.x > 0 ? 1 : -1;
    const int stepY = d.y > 0 ? 1 : -1;
    const float inf = 1e30f;
    const float deltaX = d.x != 0 ? std::fabs(1 / d.x) : inf;
    const float deltaY = d.y != 0 ? std::fabs(1 / d.y) : inf;
    float nextX = d.x != 0 ? (d.x > 0 ? float(x + 1) - p.x : p.x - float(x)) * deltaX : inf;
    float nextY = d.y != 0 ? (d.y > 0 ? float(y + 1) - p.y : p.y - float(y)) * deltaY : inf;
    for (int guard = 0; guard < 4 * (_gridW + _gridH) + 4; ++guard) {
        if (x >= 0 && y >= 0 && x < _gridW && y < _gridH)
            for (int wi : _grid[size_t(y) * size_t(_gridW) + size_t(x)])
                if (_seen[size_t(wi)] != _seenStamp) {
                    _seen[size_t(wi)] = _seenStamp;
                    out.push_back(wi);
                }
        if (nextX > 1 && nextY > 1)
            break;
        if (nextX < nextY) {
            nextX += deltaX;
            x += stepX;
        } else {
            nextY += deltaY;
            y += stepY;
        }
    }
}

namespace {

// Calls `f` with each sector across an opening from `s`.
template<typename F>
void eachNeighbour(const Level &level, int s, F f) {
    for (int wi : level.sectors[size_t(s)].walls) {
        const int other = level.walls[size_t(wi)].other(s);
        if (other != kNone && other != s)
            f(level.sectors[size_t(other)]);
    }
}

} // namespace

float Level::lowestNeighbourFloor(int s) const {
    float z = sectors[size_t(s)].floorZ;
    eachNeighbour(*this, s, [&](const Sector &n) { z = std::min(z, n.floorZ); });
    return z;
}

float Level::highestNeighbourFloor(int s) const {
    float z = -1e30f;
    eachNeighbour(*this, s, [&](const Sector &n) { z = std::max(z, n.floorZ); });
    return z < -1e29f ? sectors[size_t(s)].floorZ : z;
}

float Level::nextHigherNeighbourFloor(int s) const {
    const float own = sectors[size_t(s)].floorZ;
    float z = 1e30f;
    eachNeighbour(*this, s, [&](const Sector &n) {
        if (n.floorZ > own)
            z = std::min(z, n.floorZ);
    });
    return z > 1e29f ? own : z;
}

float Level::lowestNeighbourCeiling(int s) const {
    float z = 1e30f;
    eachNeighbour(*this, s, [&](const Sector &n) { z = std::min(z, n.ceilZ); });
    return z > 1e29f ? sectors[size_t(s)].ceilZ : z;
}

float Level::highestNeighbourCeiling(int s) const {
    float z = sectors[size_t(s)].ceilZ;
    eachNeighbour(*this, s, [&](const Sector &n) { z = std::max(z, n.ceilZ); });
    return z;
}

float Level::nextNeighbourHeight(int s, bool ceiling, bool up) const {
    const Sector &own = sectors[size_t(s)];
    const float from = ceiling ? own.ceilZ : own.floorZ;
    float z = from;
    bool found = false;
    eachNeighbour(*this, s, [&](const Sector &n) {
        const float h = ceiling ? n.ceilZ : n.floorZ;
        if ((up ? h > from : h < from) && (!found || (up ? h < z : h > z))) {
            z = h;
            found = true;
        }
    });
    return z;
}

int Level::brightestNeighbourLight(int s) const {
    int l = sectors[size_t(s)].light;
    eachNeighbour(*this, s, [&](const Sector &n) { l = std::max(l, n.light); });
    return l;
}

int Level::darkestNeighbourLight(int s) const {
    int l = sectors[size_t(s)].light;
    eachNeighbour(*this, s, [&](const Sector &n) { l = std::min(l, n.light); });
    return l;
}

} // namespace reluva::strata
