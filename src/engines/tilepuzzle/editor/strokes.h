// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::tilepuzzle {

/** Calls `visit` with each cell or pixel of a line, its ends too: the nearest at each step along the longer way. */
template<typename Visit>
void eachOnLine(Point from, Point to, const Visit &visit) {
    const int steps = std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
    if (steps == 0)
        return visit(from);
    const auto along = [steps](int a, int b, int i) {
        const int twice = 2 * (b - a) * i;
        return a + (twice >= 0 ? twice + steps : twice - steps) / (2 * steps);
    };
    for (int i = 0; i <= steps; ++i)
        visit(Point{along(from.x, to.x, i), along(from.y, to.y, i)});
}

} // namespace reluva::tilepuzzle
