// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/world/routes.h"

#include "engines/gamepp/world/landscapes.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <span>
#include <utility>

namespace reluva::gamepp {

namespace {

constexpr auto kSize = int32_t(PassabilityMap::kSize);
constexpr size_t kMostBeside = 16;
constexpr size_t kLongest = 128; // regions in a route
constexpr float kUnreached = 9999;
constexpr float kTooFar = 99999;

// Cells: up, left, down and right, then the corners between them.
constexpr Cell kSteps[] = {{0, -1}, {-1, 0}, {0, 1}, {1, 0}, {-1, -1}, {-1, 1}, {1, 1}, {1, -1}};
constexpr size_t kSides = 4;
constexpr float kDiagonal = 1.414f;

bool isOn(Cell cell) {
    return cell[0] >= 0 && cell[1] >= 0 && cell[0] < kSize && cell[1] < kSize;
}

/** Gives `does` the cells of a straight line, both ends too, until it returns true. */
template<typename Does>
void along(Cell from, Cell to, Does &&does) {
    const std::array<int32_t, 2> far{std::abs(to[0] - from[0]), std::abs(to[1] - from[1])};
    const Cell step{to[0] < from[0] ? -1 : 1, to[1] < from[1] ? -1 : 1};
    const size_t longer = far[0] > far[1] ? 0 : 1;
    const size_t other = 1 - longer;
    int32_t over = far[longer] / 2;
    Cell at = from;
    for (int32_t i = 0; i <= far[longer]; ++i) {
        if (does(at))
            return;
        over += far[other];
        if (over >= far[longer]) {
            over -= far[longer];
            at[other] += step[other];
        }
        at[longer] += step[longer];
    }
}

} // namespace

std::array<float, 3> middleOf(const PassabilityMap &map, Cell cell) {
    constexpr float kHalf = PassabilityMap::kCellSize / 2;
    return {float(cell[0]) * PassabilityMap::kCellSize + map.least[0] + kHalf, 0,
            float(cell[1]) * PassabilityMap::kCellSize + map.least[1] + kHalf};
}

Routes::Routes(const PassabilityMap &map) : _map(map), _beside(map.regions.size()) {
    const auto join = [this](uint16_t a, uint16_t b) {
        std::vector<uint16_t> &have = _beside[a];
        if (a && b && have.size() < kMostBeside && std::ranges::find(have, b) == have.end())
            have.push_back(b);
    };
    for (int32_t row = 0; row < kSize; ++row)
        for (int32_t column = 0; column < kSize; ++column) {
            const uint16_t here = regionOf({column, row});
            for (const Cell &next : {Cell{column + 1, row}, Cell{column, row + 1}})
                if (const uint16_t there = regionOf(next); there != here) {
                    join(here, there);
                    join(there, here);
                }
        }
}

uint16_t Routes::regionOf(Cell cell) const {
    return isOn(cell) ? _map.cells[size_t(cell[1]) * PassabilityMap::kSize + size_t(cell[0])] : uint16_t(0);
}

float Routes::weightOf(Cell cell, GroundWeights weights) const {
    return weights[std::min<size_t>(kindOf(regionOf(cell)), weights.size() - 1)];
}

// By 0x592f83: from where it ends, and from all the regions reached last to
// those beside them, as long as it's cheaper, and cheaper than the way there is.
std::vector<uint16_t> Routes::between(uint16_t from, uint16_t to, GroundWeights weights) const {
    if (from == to)
        return {to};
    std::vector<float> costs(_map.regions.size(), kUnreached);
    std::vector<uint16_t> next(_map.regions.size(), 0);
    float best = kTooFar;
    costs[to] = 1;
    std::vector<uint16_t> reached{to};
    std::vector<uint16_t> further;
    while (!reached.empty()) {
        further.clear();
        for (const uint16_t region : reached)
            for (const uint16_t b : _beside[region]) {
                const PassabilityMap::Region &r = _map.regions[b];
                const auto across = float((r.width + r.depth) / 2);
                const float cost = weights[std::min<size_t>(r.kind, weights.size() - 1)] * across;
                const float whole = costs[region] + cost;
                if (!(cost > 0 && costs[b] > whole && whole < best))
                    continue;
                costs[b] = whole;
                next[b] = region;
                if (b == from)
                    best = whole;
                else
                    further.push_back(b);
            }
        std::swap(reached, further);
    }
    if (costs[from] == kUnreached)
        return {from};
    std::vector<uint16_t> out;
    for (uint16_t at = from; at != to; out.push_back(at)) {
        at = next[at];
        if (out.size() >= kLongest)
            return {from};
    }
    return out;
}

// By 0x594300.
std::optional<Cell> Routes::nearestOpen(Cell from, Cell to, GroundWeights weights) const {
    if (!isOn(from) || !isOn(to) || weightOf(from, weights) == 0)
        return std::nullopt;
    std::optional<Cell> out;
    along(to, from, [&](Cell at) {
        if (weightOf(at, weights) > 0)
            out = at;
        return out.has_value();
    });
    return out;
}

// By 0x593ea0.
bool Routes::isStraight(Cell from, Cell to, GroundWeights weights) const {
    if (!isOn(from) || !isOn(to))
        return false;
    const float first = weightOf(from, weights);
    bool same = true;
    along(from, to, [&](Cell at) {
        same = weightOf(at, weights) == first;
        return !same;
    });
    return same;
}

// By 0x593480.
Routes::Path Routes::path(Cell from, Cell to, GroundWeights weights) const {
    constexpr int32_t kLargest = 48;
    constexpr int32_t kMostRound = 10;
    if (from == to || !isOn(from) || !isOn(to))
        return {};
    std::array<int32_t, 2> least{};
    std::array<int32_t, 2> size{};
    for (size_t i = 0; i < 2; ++i) {
        const int32_t low = std::min(from[i], to[i]);
        const int32_t high = std::max(from[i], to[i]);
        const int32_t round = std::min((low - high + kLargest) / 2, kMostRound);
        if (round < 1)
            return {};
        least[i] = std::max(low - round, 0);
        size[i] = std::min(high + round, kSize - 1) - least[i] + 1;
    }
    // Its edge is closed, so a step from an open cell stays in it.
    std::vector<float> hard(size_t(size[0] * size[1]), 0);
    std::vector<float> costs(hard.size(), 0);
    const auto index = [&](Cell c) { return (c[1] - least[1]) * size[0] + c[0] - least[0]; };
    for (int32_t row = 1; row + 1 < size[1]; ++row)
        for (int32_t column = 1; column + 1 < size[0]; ++column) {
            const auto i = size_t(row * size[0] + column);
            hard[i] = weightOf({column + least[0], row + least[1]}, weights);
            costs[i] = kTooFar;
        }
    const int32_t start = index(from);
    const int32_t end = index(to);
    std::array<int32_t, std::size(kSteps)> steps{};
    for (size_t i = 0; i < steps.size(); ++i)
        steps[i] = kSteps[i][1] * size[0] + kSteps[i][0];
    const auto isInside = [&](int32_t i) { return i >= 0 && size_t(i) < hard.size(); };
    const auto isOpen = [&](int32_t i) { return isInside(i) && hard[size_t(i)] > 0; };

    // Costs from where it ends, a step further at a time.
    hard[size_t(start)] = 1;
    costs[size_t(end)] = 1;
    float best = kTooFar;
    std::vector<int32_t> reached{end};
    std::vector<int32_t> next;
    while (!reached.empty()) {
        next.clear();
        for (const int32_t at : reached) {
            std::array<bool, std::size(kSteps)> open{};
            for (size_t i = 0; i < kSides; ++i)
                open[i] = isOpen(at + steps[i]);
            // Round no corner that's closed.
            for (size_t i = 0; i < kSides; ++i)
                open[kSides + i] = open[i] && open[(i + 1) % kSides] && isOpen(at + steps[kSides + i]);
            for (size_t i = 0; i < steps.size(); ++i) {
                if (!open[i])
                    continue;
                const auto other = size_t(at + steps[i]);
                const float whole = hard[other] * (i < kSides ? 1.0f : kDiagonal) + costs[size_t(at)];
                if (!(whole < costs[other] && whole < best))
                    continue;
                costs[other] = whole;
                if (int32_t(other) == start)
                    best = whole;
                else
                    next.push_back(int32_t(other));
            }
        }
        std::swap(reached, next);
    }
    if (costs[size_t(start)] == kTooFar)
        return {};
    const auto cellAt = [&](int32_t i) { return Cell{i % size[0] + least[0], i / size[0] + least[1]}; };
    const auto lowestBy = [&](int32_t at, size_t ways) {
        float lowest = costs[size_t(at)];
        int32_t onward = at;
        for (const int32_t step : std::span(steps).first(ways))
            if (isInside(at + step) && costs[size_t(at + step)] > 0 && costs[size_t(at + step)] < lowest) {
                lowest = costs[size_t(at + step)];
                onward = at + step;
            }
        return onward;
    };
    Path out{{from}, cellAt(lowestBy(start, kSides))};
    for (int32_t at = start; at != end;) {
        const int32_t onward = lowestBy(at, steps.size());
        if (onward == at)
            return {};
        at = onward;
        out.cells.push_back(cellAt(at));
    }
    return out;
}

} // namespace reluva::gamepp
