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

bool Level::freeBlock(int wall, std::vector<int> &corners) const {
    corners.clear();
    if (wall < 0 || size_t(wall) >= walls.size() || walls[size_t(wall)].twoSided())
        return false;
    const int sector = walls[size_t(wall)].front;
    // Each corner's walls: a block's have two each, both its own.
    std::vector<std::vector<int>> at(vertices.size());
    for (size_t i = 0; i < walls.size(); ++i)
        for (const int v : {walls[i].v1, walls[i].v2})
            if (v >= 0 && size_t(v) < vertices.size())
                at[size_t(v)].push_back(int(i));
    int w = wall;
    int v = walls[size_t(wall)].v2;
    for (size_t steps = 0; steps <= walls.size(); ++steps) {
        const Wall &here = walls[size_t(w)];
        if (here.twoSided() || here.front != sector || at[size_t(v)].size() != 2 || here.v1 == here.v2) {
            corners.clear();
            return false;
        }
        corners.push_back(v);
        const int next = at[size_t(v)][0] == w ? at[size_t(v)][1] : at[size_t(v)][0];
        // Going round, each wall starts where the last ends: the loop has its fronts all outward or all inward.
        if (walls[size_t(next)].v1 != v) {
            corners.clear();
            return false;
        }
        w = next;
        v = walls[size_t(w)].v2;
        if (w == wall)
            break;
    }
    if (w != wall || corners.size() < 3) {
        corners.clear();
        return false;
    }
    // Outward, its fronts face the room round it, the loop going clockwise; inward, it'd be a room of its own.
    float area = 0;
    for (size_t i = 0; i < corners.size(); ++i)
        area += cross(vertices[size_t(corners[i])], vertices[size_t(corners[(i + 1) % corners.size()])]);
    if (area >= 0) {
        corners.clear();
        return false;
    }
    return true;
}

float Level::blockSlide(const std::vector<int> &corners, Vec2 dir, float most) const {
    std::vector<bool> own(vertices.size(), false);
    for (const int c : corners)
        own[size_t(c)] = true;
    float reach = most + 1;
    for (const Wall &w : walls) {
        const bool ours = own[size_t(w.v1)] && own[size_t(w.v2)];
        if (ours)
            continue;
        const Vec2 a = start(w);
        const Vec2 b = end(w);
        // A block corner's path across another wall, or another wall's corner across the block's, going back.
        for (const int c : corners) {
            float t = 0;
            float u = 0;
            if (raySegment(vertices[size_t(c)], dir, a, b, t, u) && t >= 0)
                reach = std::min(reach, t);
        }
        for (size_t i = 0; i < corners.size(); ++i) {
            const Vec2 c = vertices[size_t(corners[i])];
            const Vec2 d = vertices[size_t(corners[(i + 1) % corners.size()])];
            for (const Vec2 q : {a, b}) {
                float t = 0;
                float u = 0;
                if (raySegment(q, dir * -1.0f, c, d, t, u) && t >= 0)
                    reach = std::min(reach, t);
            }
        }
    }
    const float slide = std::min(most, reach - 1);
    return slide >= 1 ? slide : 0;
}

} // namespace reluva::strata
