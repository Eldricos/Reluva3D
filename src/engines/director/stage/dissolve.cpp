// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/dissolve.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace reluva::director {

namespace {

/**
 * When a pixel comes, 0 first and 63 last: the usual 8 by 8 ordered dither.
 * The player's own 65 patterns, its `PAT#` 1413 "Dissolves", are in this order.
 */
int turnOf(int x, int y) {
    int turn = 0;
    for (int bit = 0; bit < 3; ++bit) {
        const int down = y >> bit & 1;
        const int across = (x >> bit & 1) ^ down;
        turn = turn << 2 | across << 1 | down;
    }
    return turn;
}

} // namespace

void dissolve(const Surface &before, const Surface &after, int step, Surface &out) {
    out = before;
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
            if (turnOf(x, y) < step)
                std::copy_n(after.row(y) + ptrdiff_t(x) * 4, 4, out.row(y) + ptrdiff_t(x) * 4);
}

} // namespace reluva::director
