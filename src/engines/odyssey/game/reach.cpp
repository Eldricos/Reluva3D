// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/game/reach.h"

#include "engines/odyssey/render/area.h"

#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <set>
#include <tuple>

namespace reluva::odyssey {

Reach reach(const Area &area, const std::array<float, 3> &start, float spacing) {
    Reach out;
    out.rooms.assign(area.rooms().size(), false);
    const std::optional<float> ground = area.groundAt(start[0], start[1], start[2]);
    if (!ground || spacing <= 0)
        return out;
    // A place by its step across and its height to the metre, so that floors
    // one over the other stay apart.
    using Key = std::tuple<int32_t, int32_t, int32_t>;
    const auto keyOf = [&](int32_t i, int32_t j, float z) { return Key{i, j, int32_t(std::floor(z))}; };
    struct Place {
        int32_t i;
        int32_t j;
        float z;
    };
    std::set<Key> seen;
    std::deque<Place> next;
    seen.insert(keyOf(0, 0, *ground));
    next.push_back({0, 0, *ground});
    const auto at = [&](int32_t i, int32_t j, float z) {
        return std::array<float, 3>{start[0] + float(i) * spacing, start[1] + float(j) * spacing, z};
    };
    const std::array<std::array<int32_t, 2>, 4> ways{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
    while (!next.empty()) {
        const Place p = next.front();
        next.pop_front();
        ++out.places;
        const std::array<float, 3> here = at(p.i, p.j, p.z);
        if (const std::optional<size_t> room = area.roomUnder(here[0], here[1], here[2]))
            out.rooms[*room] = true;
        for (const auto &w : ways) {
            const std::array<float, 3> there = at(p.i + w[0], p.j + w[1], p.z);
            const std::optional<float> z = area.groundAt(there[0], there[1], p.z);
            if (!z || area.blocked(here, {there[0], there[1], *z}))
                continue;
            if (seen.insert(keyOf(p.i + w[0], p.j + w[1], *z)).second)
                next.push_back({p.i + w[0], p.j + w[1], *z});
        }
    }
    return out;
}

} // namespace reluva::odyssey
