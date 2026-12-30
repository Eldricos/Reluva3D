// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/area_map.h"

#include "engines/odyssey/formats/gff.h"

namespace reluva::odyssey {

namespace {

// A MapPt field in the map's pixels: a float a fraction of `size`, rounded
// as the program's float-to-int does, after adding a half.
int mapPoint(const GFFStruct &map, const char *label, int size) {
    const GFFField *f = map.find(label);
    if (!f)
        return 0;
    if (f->type() == GFFType::kFloat)
        return int(map.getFloat(label) * float(size) + 0.5f);
    return int(map.getInt(label));
}

} // namespace

bool AreaMap::read(const GFFStruct &are) {
    const GFFStruct *map = are.getStruct("Map");
    if (!map)
        return false;
    northAxis = int(map->getInt("NorthAxis"));
    zoom = int(map->getInt("MapZoom", 1));
    resolution = int(map->getInt("MapResX"));
    world1 = {map->getFloat("WorldPt1X"), map->getFloat("WorldPt1Y")};
    world2 = {map->getFloat("WorldPt2X"), map->getFloat("WorldPt2Y")};
    map1 = {mapPoint(*map, "MapPt1X", kWidth), mapPoint(*map, "MapPt1Y", kHeight)};
    map2 = {mapPoint(*map, "MapPt2X", kWidth), mapPoint(*map, "MapPt2Y", kHeight)};
    if (map1[0] == map2[0] || map1[1] == map2[1])
        return false;
    // Each axis's world units a pixel, and the world's value at pixel 0,
    // from the two points turned (0x5789b0).
    const std::array<float, 2> a = turned(world1[0], world1[1]);
    const std::array<float, 2> b = turned(world2[0], world2[1]);
    _scaleX = (b[0] - a[0]) / float(map2[0] - map1[0]);
    _scaleY = (b[1] - a[1]) / float(map2[1] - map1[1]);
    _offsetX = a[0] - float(map1[0]) * _scaleX;
    _offsetY = a[1] - float(map1[1]) * _scaleY;
    return _scaleX != 0 && _scaleY != 0;
}

// The world's axes as the map's, by NorthAxis (0x578a20).
std::array<float, 2> AreaMap::turned(float x, float y) const {
    switch (northAxis) {
    case 1:
        return {-x, -y};
    case 2:
        return {y, -x};
    case 3:
        return {-y, x};
    default:
        return {x, y};
    }
}

std::array<float, 2> AreaMap::place(float x, float y) const {
    const std::array<float, 2> t = turned(x, y);
    return {(t[0] - _offsetX) / _scaleX, (t[1] - _offsetY) / _scaleY};
}

std::optional<std::array<int, 2>> AreaMap::pixel(float x, float y) const {
    const std::array<float, 2> p = place(x, y);
    const std::array<int, 2> at{int(p[0] + 0.5f), int(p[1] + 0.5f)};
    if (at[0] < 0 || at[0] > kWidth || at[1] < 0 || at[1] > kHeight)
        return std::nullopt;
    return at;
}

} // namespace reluva::odyssey
