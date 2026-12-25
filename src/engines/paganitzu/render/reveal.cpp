// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/render/reveal.h"

#include "common/random.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace reluva::paganitzu {

namespace {

/** The squares' columns and rows, from the middle out (by 16bc:0006 in paga1.001). */
std::vector<Point> spiral(int columns, int rows) {
    std::vector<Point> squares;
    std::vector<bool> taken(size_t(columns * rows)); // a ring of one row or column passes it twice
    const auto take = [&](int x, int y) {
        const size_t square = size_t(y * columns + x);
        if (!taken[square])
            squares.emplace_back(x, y);
        taken[square] = true;
    };
    const int rings = (std::min(columns, rows) + 1) / 2;
    for (int ring = rings - 1; ring >= 0; --ring) {
        const int right = columns - 1 - ring;
        const int bottom = rows - 1 - ring;
        for (int x = ring + 1; x <= right; ++x)
            take(x, ring);
        for (int y = ring + 1; y <= bottom; ++y)
            take(right, y);
        for (int x = right - 1; x >= ring; --x)
            take(x, bottom);
        for (int y = bottom; y >= ring; --y)
            take(ring, y);
    }
    return squares;
}

} // namespace

std::vector<RevealPiece> revealPieces(Reveal way, int width, int height, int grain, std::mt19937 &random) {
    std::vector<RevealPiece> pieces;
    if (way == Reveal::kFromRight) {
        for (int shown = grain; shown < width; shown += grain)
            pieces.push_back({{0, 0, shown, height}, {width - shown, 0}});
        pieces.push_back({{0, 0, width, height}, {}});
        return pieces;
    }
    const int columns = (width + grain - 1) / grain;
    const int rows = (height + grain - 1) / grain;
    std::vector<Point> squares;
    if (way == Reveal::kSpiral) {
        squares = spiral(columns, rows);
    } else {
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x)
                squares.emplace_back(x, y);
        for (size_t left = squares.size(); left > 1; --left)
            std::swap(squares[left - 1], squares[random::below(random, uint32_t(left))]);
    }
    for (const Point square : squares) {
        const Point at(square.x * grain, square.y * grain);
        pieces.push_back({{at.x, at.y, std::min(at.x + grain, width), std::min(at.y + grain, height)}, at});
    }
    return pieces;
}

} // namespace reluva::paganitzu
