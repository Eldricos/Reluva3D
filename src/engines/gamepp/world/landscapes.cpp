// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/landscapes.h"

#include "common/log.h"
#include "engines/gamepp/game_files.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace reluva::gamepp {

namespace {

constexpr float kPastEdge = 0.01f; // how far inside the last point a fold starts

/** Where along `points` a place is, folded back at both ends. */
float along(float at, float least, float most, uint32_t points) {
    const auto size = float(points);
    float out = (at - least) * ((size - 1) / (most - least));
    if (out < 0)
        out = -out;
    if (out >= size)
        out = size - (out - size + kPastEdge);
    return out;
}

} // namespace

float groundHeight(const HeightMap &map, float x, float z) {
    if (!map.width || !map.depth)
        return 0;
    const float column = along(x, map.bounds.least[0], map.bounds.most[0], map.width);
    const float row = along(z, map.bounds.least[2], map.bounds.most[2], map.depth);
    if (!(column >= 0 && column < float(map.width) && row >= 0 && row < float(map.depth)))
        return 0;
    const auto left = uint32_t(column);
    const auto top = uint32_t(row);
    const uint32_t right = std::min(left + 1, map.width - 1);
    const uint32_t bottom = std::min(top + 1, map.depth - 1);
    const auto height = [&map](uint32_t c, uint32_t r) { return map.heights[size_t(r) * map.width + c]; };
    // A height of 0 is a hole, which takes its neighbour's.
    uint16_t a = height(left, top);
    uint16_t b = height(right, top);
    uint16_t c = height(left, bottom);
    uint16_t d = height(right, bottom);
    if (!a)
        a = b ? b : c;
    if (!b)
        b = a ? a : d;
    if (!c)
        c = d ? d : a;
    if (!d)
        d = c ? c : b;
    const float across = column - float(left);
    const float down = row - float(top);
    const float above = (float(b) - float(a)) * across + float(a);
    const float below = (float(d) - float(c)) * across + float(c);
    return ((below - above) * down + above) * map.step() + map.bounds.least[1];
}

std::array<int32_t, 2> cellOf(const PassabilityMap &map, float x, float z) {
    const auto cell = [](float from) {
        // Far enough off to be off the map, and near enough to be a whole number.
        constexpr float kFar = 1e6f;
        return int32_t(std::floor(std::clamp(from / PassabilityMap::kCellSize, -kFar, kFar)));
    };
    return {cell(x - map.least[0]), cell(z - map.least[1])};
}

uint32_t groundKind(const PassabilityMap &map, int32_t column, int32_t row) {
    constexpr auto kSize = int32_t(PassabilityMap::kSize);
    if (column < 0 || row < 0 || column >= kSize || row >= kSize)
        return 0;
    return map.regions[map.cells[size_t(row) * PassabilityMap::kSize + size_t(column)]].kind;
}

template<typename Map, typename Read>
const Map *Landscapes::read(std::map<std::string, std::unique_ptr<Map>> &have, const std::string &path, Read &&how) {
    const auto [it, isNew] = have.try_emplace(path);
    if (isNew) {
        std::vector<uint8_t> data;
        auto map = std::make_unique<Map>();
        Error err = _files.main().read(path, data);
        if (!err)
            err = how(data, *map);
        if (err)
            log::warning("%s: %s", path.c_str(), err.message.c_str());
        else
            it->second = std::move(map);
    }
    return it->second.get();
}

const HeightMap *Landscapes::heights(const std::string &path) {
    return read(_heights, path, readHeightMap);
}
const GradeMap *Landscapes::grades(const std::string &path) {
    return read(_grades, path, readGradeMap);
}
const PassabilityMap *Landscapes::ways(const std::string &path) {
    return read(_ways, path, readPassabilityMap);
}
const VisibleMap *Landscapes::views(const std::string &path) {
    return read(_views, path, readVisibleMap);
}

} // namespace reluva::gamepp
