// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/cga.h"

namespace reluva::cga {

const std::array<Color, 16> kColors = {{
    {0x00, 0x00, 0x00},
    {0x00, 0x00, 0xaa},
    {0x00, 0xaa, 0x00},
    {0x00, 0xaa, 0xaa},
    {0xaa, 0x00, 0x00},
    {0xaa, 0x00, 0xaa},
    {0xaa, 0x55, 0x00}, // brown: the monitor halves the green of what would be dark yellow
    {0xaa, 0xaa, 0xaa},
    {0x55, 0x55, 0x55},
    {0x55, 0x55, 0xff},
    {0x55, 0xff, 0x55},
    {0x55, 0xff, 0xff},
    {0xff, 0x55, 0x55},
    {0xff, 0x55, 0xff},
    {0xff, 0xff, 0x55},
    {0xff, 0xff, 0xff},
}};

std::array<Color, 4> palette(ColorSet set, bool bright, int background) {
    constexpr uint8_t kSets[3][3] = {{2, 4, 6}, {3, 5, 7}, {3, 4, 7}};
    std::array<Color, 4> colors;
    colors[0] = kColors[size_t(background) & 15];
    for (size_t i = 0; i < 3; ++i)
        colors[i + 1] = kColors[size_t(kSets[size_t(set)][i]) + (bright ? 8 : 0)];
    return colors;
}

bool unpack(std::span<const uint8_t> packed, int width, int height, Surface &out) {
    if (width <= 0 || height <= 0 || packed.size() / rowBytes(width) < size_t(height))
        return false;
    out.create(width, height, PixelFormat::kCLUT8);
    for (int y = 0; y < height; ++y) {
        const uint8_t *from = packed.data() + size_t(y) * rowBytes(width);
        uint8_t *to = out.row(y);
        for (int x = 0; x < width; ++x)
            to[x] = from[x / 4] >> (6 - x % 4 * 2) & 3;
    }
    return true;
}

} // namespace reluva::cga
