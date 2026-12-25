// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/shapes.h"

#include "graphics/draw.h"
#include "graphics/pc_font.h"

namespace reluva::wof {

namespace {

// The library's own way round an oval (0x7e73), in thousandths of a pixel.
constexpr int kUnit = 1000;
// What it's told of the screen's shape, 4 by 6 (0x13c9), as thousandths, rounded down (0x5b03).
constexpr int kAcross = 4 * kUnit / 6;
constexpr int kDown = 6 * kUnit / 4;
// The capitals' lowest row in their 8 (0x68c2).
constexpr int kBaseline = 6;

constexpr int rounded(int thousandths) {
    return (thousandths + kUnit / 2) / kUnit;
}

} // namespace

void fillRound(Surface &surface, int x, int y, int radius, Ink ink) {
    const auto rows = [&](int up, int half) {
        draw::fillRect(surface, x - half, y - up, 2 * half + 1, 1, ink);
        draw::fillRect(surface, x - half, y + up, 2 * half + 1, 1, ink);
    };
    if (radius <= 0)
        return;
    // Down the sides a row at a time, until the outline goes in faster than it goes down.
    int across = radius * kUnit;
    int half = radius;
    int up = 0;
    while (true) {
        half = rounded(across);
        rows(up, half);
        ++up;
        const int slope = up * kDown / half;
        if (slope >= kDown)
            break;
        across -= slope;
    }
    // Then a column at a time to the top.
    int height = up * kUnit;
    for (int column = half - 1; column >= 0; --column) {
        up = rounded(height);
        rows(up, column);
        height += (column - 1) * kAcross / up;
    }
}

void turnOver(Surface &surface, const Rect &part) {
    for (int y = part.top; y < part.bottom; ++y)
        for (int x = part.left; x < part.right; ++x)
            *draw::at(surface, x, y) ^= kYellow;
}

void write(Surface &surface, int x, int y, std::string_view text, Ink ink, Spacing spacing) {
    for (const char c : text) {
        pc_font::draw(surface, x, y - kBaseline, std::string_view(&c, 1), ink);
        x += c == ' ' ? int(spacing) : pc_font::kSize;
    }
}

} // namespace reluva::wof
