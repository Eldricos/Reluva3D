// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/enlarged.h"

#include <algorithm>
#include <cstddef>

namespace reluva::jedi {

void putPixel(Surface &screen, int scale, int x, int y, uint8_t color) {
    if (x < 0 || y < 0 || (x + 1) * scale > screen.w || (y + 1) * scale > screen.h)
        return;
    for (int row = y * scale; row < (y + 1) * scale; ++row)
        std::fill_n(screen.row(row) + x * scale, scale, color);
}

void putInMiddle(const std::vector<uint8_t> &pixels, const ScreenSize &size, uint8_t sides, Surface &screen) {
    if (size.isOriginal()) {
        screen.pixels = pixels;
        return;
    }
    for (int y = 0; y < kScreenHeight; ++y) {
        uint8_t *const first = screen.row(y * size.scale);
        std::fill_n(first, screen.w, sides);
        uint8_t *to = first + size.left();
        for (int x = 0; x < kScreenWidth; ++x, to += size.scale)
            std::fill_n(to, size.scale, pixels[size_t(y) * kScreenWidth + size_t(x)]);
        for (int again = 1; again < size.scale; ++again)
            std::copy_n(first, screen.w, screen.row(y * size.scale + again));
    }
}

} // namespace reluva::jedi
