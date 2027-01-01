// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/pages/viewers.h"

namespace reluva::director {

void outline(const std::vector<Undrawn> &sprites, Surface &out) {
    constexpr Color kColor = {230, 60, 60};
    const auto set = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= out.w || y >= out.h)
            return;
        uint8_t *pixel = out.row(y) + ptrdiff_t(x) * 4;
        pixel[0] = kColor.r;
        pixel[1] = kColor.g;
        pixel[2] = kColor.b;
    };
    for (const Undrawn &sprite : sprites) {
        for (int x = 0; x < sprite.width; ++x) {
            set(sprite.left + x, sprite.top);
            set(sprite.left + x, sprite.top + sprite.height - 1);
        }
        for (int y = 0; y < sprite.height; ++y) {
            set(sprite.left, sprite.top + y);
            set(sprite.left + sprite.width - 1, sprite.top + y);
        }
    }
}

} // namespace reluva::director
