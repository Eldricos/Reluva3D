// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/glide/video_filter.h"

#include "graphics/glide/glide_defs.h"
#include "graphics/glide/pixel.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

namespace reluva::glide {

namespace {

// 16ths of an 8-bit level, so the dither taken out keeps its fraction.
constexpr int kSub = 16;

// One row's channels, red, green and blue, undithered, in 16ths of a level.
// to565 added (2k + 1) / (2n) of a step before truncating, which keeps half
// a step on average, so (2k + 1 - n) / (2n) of a step comes off.
void undither(const uint16_t *row, int width, int y, int ditherMode, std::vector<std::array<int, 3>> &out) {
    // What comes off at each of the row's four places in the matrix (the
    // 2x2 one's two repeated), worked out once for the row.
    std::array<std::array<int, 3>, 4> off{};
    if (ditherMode == kDither4x4 || ditherMode == kDither2x2) {
        const bool four = ditherMode == kDither4x4;
        const int n = four ? 16 : 4;
        for (int at = 0; at < 4; ++at) {
            const int k = four ? kBayer4x4[(y & 3) * 4 + at] : kBayer2x2[(y & 1) * 2 + (at & 1)];
            for (int ch = 0; ch < 3; ++ch) {
                const int steps = ch == 1 ? 63 : 31;
                off[size_t(at)][size_t(ch)] = (2 * k + 1 - n) * 255 * kSub / (2 * n * steps);
            }
        }
    }
    for (int x = 0; x < width; ++x) {
        const Rgba c = from565(row[x]);
        const std::array<int, 3> &o = off[size_t(x & 3)];
        out[size_t(x)] = {c.r * kSub - o[0], c.g * kSub - o[1], c.b * kSub - o[2]};
    }
}

} // namespace

void videoFilter(const uint16_t *pixels, int width, int height, int ditherMode, int maxDelta,
                 const Pipeline::GammaTables &gamma, Surface &out) {
    if (out.w != width || out.h != height || out.format != PixelFormat::kRGBA32)
        out.create(width, height, PixelFormat::kRGBA32);
    if (width <= 0 || height <= 0)
        return;
    std::vector<std::array<int, 3>> row(static_cast<size_t>(width));
    std::vector<std::array<int, 3>> below(static_cast<size_t>(width));
    undither(pixels, width, 0, ditherMode, row);
    const int delta = maxDelta * kSub;
    for (int y = 0; y < height; ++y) {
        const bool last = y + 1 == height;
        if (!last)
            undither(pixels + size_t(y + 1) * size_t(width), width, y + 1, ditherMode, below);
        uint8_t *dst = out.row(y);
        for (int x = 0; x < width; ++x, dst += 4) {
            const std::array<int, 3> &c = row[size_t(x)];
            for (int ch = 0; ch < 3; ++ch) {
                int sum = c[size_t(ch)];
                if (last || x + 1 == width) {
                    sum *= 4;
                } else {
                    for (const int n : {row[size_t(x + 1)][size_t(ch)], below[size_t(x)][size_t(ch)],
                                        below[size_t(x + 1)][size_t(ch)]})
                        sum += std::abs(n - c[size_t(ch)]) > delta ? c[size_t(ch)] : n;
                }
                const int level = std::clamp((sum + 2 * kSub) / (4 * kSub), 0, 255);
                dst[ch] = gamma[size_t(ch)][size_t(level)];
            }
            dst[3] = 255;
        }
        std::swap(row, below);
    }
}

} // namespace reluva::glide
