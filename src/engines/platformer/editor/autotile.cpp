// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/editor/autotile.h"

#include <algorithm>
#include <map>
#include <utility>

namespace reluva::platformer {

namespace {

// The neighbours in neighbour:: bits' order, from the place.
constexpr int kAround[8][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};

using Overlay = std::map<std::pair<int, int>, uint16_t>; // by (y, x), so that it's in rows

uint16_t tileAt(const Level &level, Plane plane, const Overlay &over, int x, int y) {
    const auto it = over.find({y, x});
    return it != over.end() ? it->second : level.tile(plane, x, y);
}

uint8_t neighboursOf(const Level &level, Plane plane, const Overlay &over, const TileGroup &group, int x, int y) {
    uint8_t bits = 0;
    for (int i = 0; i < 8; ++i) {
        const int nx = x + kAround[i][0];
        const int ny = y + kAround[i][1];
        const bool in = level.inside(nx, ny) ? group.has(tileAt(level, plane, over, nx, ny)) : !group.openEdge;
        if (in)
            bits |= uint8_t(1 << i);
    }
    return bits;
}

TileAround aroundOf(const Level &level, Plane plane, const Overlay &over, const TileSet &tiles, int x, int y) {
    TileAround out;
    out.info = &tiles.info;
    out.groups = &tiles.groups;
    for (int i = 0; i < 8; ++i)
        out.tiles[size_t(i)] = tileAt(level, plane, over, std::clamp(x + kAround[i][0], 0, level.width - 1),
                                      std::clamp(y + kAround[i][1], 0, level.height - 1));
    return out;
}

} // namespace

TileAround tilesAround(const Level &level, Plane plane, const TileSet &tiles, int x, int y) {
    return aroundOf(level, plane, {}, tiles, x, y);
}

uint8_t groupNeighbours(const Level &level, Plane plane, const TileGroup &group, int x, int y) {
    return neighboursOf(level, plane, {}, group, x, y);
}

const TileGroup *groupOf(const std::vector<TileGroup> &groups, uint16_t tile, const TileGroup *prefer) {
    if (tile == 0)
        return nullptr;
    if (prefer && prefer->isPiece(tile))
        return prefer;
    for (const TileGroup &group : groups)
        if (group.isPiece(tile))
            return &group;
    return nullptr;
}

uint16_t groupTile(const TileGroup &group) {
    // A rule with letters is for a place among other tiles: grass's dirt under a pole, not its top.
    for (const TileRule &rule : group.rules)
        if (!rule.tiles.empty() && !rule.asksAny())
            return rule.tiles.front();
    for (const TileRule &rule : group.rules)
        if (!rule.tiles.empty())
            return rule.tiles.front();
    return 0;
}

std::vector<PlacedTile> autotile(const Level &level, Plane plane, const TileSet &tiles, const TileGroup *prefer,
                                 const std::vector<PlacedTile> &painted) {
    const std::vector<TileGroup> &groups = tiles.groups;
    Overlay over;
    for (const PlacedTile &p : painted)
        if (level.inside(p.x, p.y))
            over[{p.y, p.x}] = p.tile;
    // What's painted and what's around it, each once.
    Overlay around;
    for (const auto &[at, tile] : over)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (level.inside(at.second + dx, at.first + dy))
                    around[{at.first + dy, at.second + dx}] = 0;
    // Picking gives a place another of its group's pieces, which its neighbours count as they did: what's picked
    // doesn't hang on the order, and all of it is worked out from the tiles as painted.
    for (auto &[at, picked] : around) {
        const int x = at.second;
        const int y = at.first;
        const uint16_t tile = tileAt(level, plane, over, x, y);
        picked = tile;
        if (const TileGroup *group = groupOf(groups, tile, prefer))
            if (const TileAround a = aroundOf(level, plane, over, tiles, x, y);
                const uint16_t t = group->pick(neighboursOf(level, plane, over, *group, x, y), x, y, &a))
                picked = t;
    }
    std::vector<PlacedTile> changes;
    for (const auto &[at, tile] : around)
        if (level.tile(plane, at.second, at.first) != tile)
            changes.push_back({at.second, at.first, tile});
    return changes;
}

} // namespace reluva::platformer
