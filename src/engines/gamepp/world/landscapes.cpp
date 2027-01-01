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

/** Nothing where a fold still leaves it off the map. */
std::optional<float> heightAt(const HeightMap &map, float x, float z) {
    if (!map.width || !map.depth)
        return std::nullopt;
    const float column = along(x, map.bounds.least[0], map.bounds.most[0], map.width);
    const float row = along(z, map.bounds.least[2], map.bounds.most[2], map.depth);
    if (!(column >= 0 && column < float(map.width) && row >= 0 && row < float(map.depth)))
        return std::nullopt;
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

using Place = std::array<float, 3>;

// Brings a line's start onto the map, by the axis it's off.
bool bringIn(const HeightMap &map, Place &at, const Place &by, size_t axis) {
    constexpr float kInside = 0.001f;
    const auto move = [&](float away) {
        if (by[axis] == 0)
            return false;
        const float part = 1 / by[axis];
        for (size_t k = 0; k < 3; ++k)
            at[k] += away * by[k] * part;
        return true;
    };
    if (at[axis] <= map.bounds.least[axis] && !move(map.bounds.least[axis] + kInside - at[axis]))
        return false;
    return at[axis] < map.bounds.most[axis] || move(map.bounds.most[axis] - kInside - at[axis]);
}

} // namespace

float groundHeight(const HeightMap &map, float x, float z) {
    return heightAt(map, x, z).value_or(0.0f);
}

std::optional<Place> groundMet(const HeightMap &map, const Place &from, const Place &by, int32_t halvings) {
    for (const size_t axis : {size_t(0), size_t(2)})
        if ((from[axis] <= map.bounds.least[axis] && by[axis] <= 0) ||
            (from[axis] >= map.bounds.most[axis] && by[axis] >= 0))
            return std::nullopt;
    if (by[0] * by[0] + by[1] * by[1] + by[2] * by[2] == 0)
        return std::nullopt;
    Place at = from;
    if (!bringIn(map, at, by, 0) || !bringIn(map, at, by, 2))
        return std::nullopt;
    const float wide = map.bounds.most[0] - map.bounds.least[0];
    const float deep = map.bounds.most[2] - map.bounds.least[2];
    const float most = wide * wide + deep * deep;
    std::optional<float> ground = heightAt(map, at[0], at[2]);
    // The next place along, and the ground's height there; not past the map.
    const auto next = [&] {
        float away = 0;
        for (size_t k = 0; k < 3; ++k) {
            at[k] += by[k];
            away += (at[k] - from[k]) * (at[k] - from[k]);
        }
        ground = away <= most ? heightAt(map, at[0], at[2]) : std::nullopt;
    };
    while (ground && *ground > at[1]) // one that starts under it comes out first
        next();
    Place over = at;
    while (ground && *ground <= at[1]) {
        over = at;
        next();
    }
    if (!ground)
        return std::nullopt;
    Place under = at;
    const auto middle = [&] {
        return Place{(over[0] + under[0]) * 0.5f, (over[1] + under[1]) * 0.5f, (over[2] + under[2]) * 0.5f};
    };
    for (int32_t i = 0; i < halvings; ++i) {
        const Place half = middle();
        (groundHeight(map, half[0], half[2]) > half[1] ? under : over) = half;
    }
    Place out = middle();
    out[1] = groundHeight(map, out[0], out[2]);
    return out;
}

bool isOverGround(const HeightMap &map, const Place &from, const Place &to, float step) {
    const float x = to[0] - from[0];
    const float z = to[2] - from[2];
    const float furthest = std::max(std::abs(x), std::abs(z));
    // The original doesn't look along a line that keeps to either axis.
    if (x == 0 || z == 0)
        return true;
    const float part = 1 / (furthest / std::abs(step));
    if (!(part > 0))
        return true;
    const Place by{x * part, (to[1] - from[1]) * part, z * part};
    Place at = from;
    for (float done = 0; done < 1; done += part) {
        for (size_t k = 0; k < 3; ++k)
            at[k] += by[k];
        if (groundHeight(map, at[0], at[2]) > at[1])
            return false;
    }
    return true;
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
