// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/test_pattern.h"

#include "common/maths.h"

namespace reluva::test_pattern {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

void indices(Surface &out) {
    out.create(kWidth, kHeight, PixelFormat::kCLUT8);
    for (int y = 0; y < kHeight; ++y) {
        uint8_t *row = out.row(y);
        for (int x = 0; x < kWidth; ++x) {
            const double v = maths::sin(x / 16.0) + maths::sin(y / 8.0) + maths::sin((x + y) / 16.0) +
                             maths::sin(maths::hypot(x - 160, y - 100) / 8.0);
            row[x] = static_cast<uint8_t>((v + 4) / 8 * 254);
        }
    }
}

void palette(uint64_t ms, Color (&out)[256]) {
    const double shift = double(ms) / 1000.0;
    for (int i = 0; i < 255; ++i) {
        const double a = i / 254.0 * 2 * kPi + shift;
        out[i].r = static_cast<uint8_t>(127 + 127 * maths::sin(a));
        out[i].g = static_cast<uint8_t>(127 + 127 * maths::sin(a + 2 * kPi / 3));
        out[i].b = static_cast<uint8_t>(127 + 127 * maths::sin(a + 4 * kPi / 3));
    }
    out[255] = {255, 255, 255};
}

void picture(uint64_t ms, Surface &out) {
    Surface plasma;
    indices(plasma);
    Color colours[256];
    palette(ms, colours);
    out.create(kWidth, kHeight, PixelFormat::kRGBA32);
    for (int y = 0; y < kHeight; ++y) {
        const uint8_t *from = plasma.row(y);
        uint8_t *to = out.row(y);
        for (int x = 0; x < kWidth; ++x) {
            const Color &c = colours[from[x]];
            to[x * 4] = c.r;
            to[x * 4 + 1] = c.g;
            to[x * 4 + 2] = c.b;
            to[x * 4 + 3] = 255;
        }
    }
}

} // namespace reluva::test_pattern
