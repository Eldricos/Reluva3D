// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/formats/palette.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace reluva::director {

namespace {

constexpr Color rgb(uint32_t value) {
    return {uint8_t(value >> 16), uint8_t(value >> 8), uint8_t(value)};
}

constexpr uint32_t value(int r, int g, int b) {
    return uint32_t(r) << 16 | uint32_t(g) << 8 | uint32_t(b);
}

Palette makeWindowsPalette(bool version4) {
    // Windows' last ten colours, then what isn't in the order of the rest.
    std::vector<uint32_t> colors = {0xffffff, 0x00ffff, 0xff00ff, 0x0000ff, 0xffff00, 0x00ff00, 0xff0000,
                                    0x808080, 0xa0a0a4, 0xfffbf0, 0x333333, 0x996600, 0x336633, 0x003399,
                                    0xcc00ff, 0x880000, 0xffcc66, 0xff99cc, 0xdddddd, 0xff9900};
    const std::set<uint32_t> taken(colors.begin(), colors.end());
    // The cube of six steps of red, green and blue, from its pale end; of the
    // brightest red, only what has less green. Colours taken already aren't
    // repeated: Windows' own are left out, and the others are 8 off.
    const std::map<uint32_t, uint32_t> moved = {
        {0xcc00ff, 0xd408ff}, {0x996600, 0xa16600}, {0x336633, 0x336e33}, {0x333333, 0x33333b}, {0x003399, 0x0033a1}};
    for (int r = 255; r >= 0; r -= 51)
        for (int g = r == 255 ? 102 : 255; g >= 0; g -= 51)
            for (int b = 255; b >= 0; b -= 51) {
                const uint32_t color = value(r, g, b);
                if (moved.count(color))
                    colors.push_back(moved.at(color));
                else if (color != 0 && !taken.count(color))
                    colors.push_back(color);
            }
    // What each primary has between the cube's steps.
    for (const int shift : {16, 8, 0})
        for (const uint32_t step : {0xeeU, 0xddU, 0xaaU, 0x88U, 0x77U, 0x55U, 0x44U, 0x22U, 0x11U})
            colors.push_back(taken.count(step << shift) ? 0x900000 : step << shift);
    for (const uint32_t color : {0x222230U, 0xff9999U, 0xffccffU, 0x99d4ffU, 0x99d499U, 0xffff99U, 0xf0f0f0U})
        colors.push_back(color);
    // Windows' first ten; version 4 had the dark ones lighter.
    colors.push_back(version4 ? 0xa4c8f0 : 0xa6c8f0);
    colors.push_back(0xc0dcc0);
    colors.push_back(0xc0c0c0);
    const int dark = version4 ? 0xbf : 0x80;
    for (const int bits : {3, 5, 1, 6, 2, 4, 0})
        colors.push_back(value(bits & 4 ? dark : 0, bits & 2 ? dark : 0, bits & 1 ? dark : 0));

    Palette palette{};
    std::transform(colors.begin(), colors.end(), palette.begin(), rgb);
    return palette;
}

} // namespace

const Palette *builtInPalette(int number) {
    static const Palette kVersion4 = makeWindowsPalette(true);
    static const Palette kVersion5 = makeWindowsPalette(false);
    if (number == -100)
        return &kVersion4;
    return number == -101 ? &kVersion5 : nullptr;
}

} // namespace reluva::director
