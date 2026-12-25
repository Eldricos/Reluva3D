// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/content/paint.h"

#include "common/maths.h"
#include "graphics/font.h"

#include <cmath>

namespace reluva::strata::paint {

namespace {

uint32_t mix(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}

float smooth(float t) {
    return t * t * (3 - 2 * t);
}

constexpr int kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

} // namespace

float hash(int x, int y, uint32_t seed) {
    const uint32_t h = mix(uint32_t(x) * 0x9e3779b1u ^ mix(uint32_t(y) * 0x85ebca77u ^ mix(seed)));
    return float(h >> 8) / float(1 << 24);
}

float valueNoise(float x, float y, float cell, int period, uint32_t seed) {
    const float fx = x / cell;
    const float fy = y / cell;
    const int ix = int(std::floor(fx));
    const int iy = int(std::floor(fy));
    const float tx = smooth(fx - float(ix));
    const float ty = smooth(fy - float(iy));
    auto at = [&](int cx, int cy) {
        cx = ((cx % period) + period) % period;
        cy = ((cy % period) + period) % period;
        return hash(cx, cy, seed);
    };
    const float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * tx;
    const float b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * tx;
    return a + (b - a) * ty;
}

float fbm(float x, float y, float cell, int period, int octaves, uint32_t seed) {
    float sum = 0;
    float weight = 0.5f;
    float total = 0;
    for (int i = 0; i < octaves && cell >= 1; ++i) {
        sum += valueNoise(x, y, cell, period, seed + uint32_t(i) * 101) * weight;
        total += weight;
        weight *= 0.5f;
        cell /= 2;
        period *= 2;
    }
    return total > 0 ? sum / total : 0;
}

uint8_t shade(Ramp ramp, float s, int x, int y) {
    // Grain rather than a regular pattern, which shows as a checkerboard close up.
    const float dither = (hash(x, y, 0x5eed) + (float(kBayer[y & 3][x & 3]) + 0.5f) / 16) / 2 - 0.5f;
    return rampIndex(ramp, int(std::floor(s + dither + 0.5f)));
}

void rect(Pic &p, int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            p.put(x, y, c);
}

void line(Pic &p, float x0, float y0, float x1, float y1, float width, uint8_t c) {
    const float len = float(maths::hypot(x1 - x0, y1 - y0));
    const int steps = int(len * 2) + 1;
    const float r = width / 2;
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i) / float(steps);
        const float cx = x0 + (x1 - x0) * t;
        const float cy = y0 + (y1 - y0) * t;
        for (int y = int(cy - r); y <= int(cy + r); ++y)
            for (int x = int(cx - r); x <= int(cx + r); ++x)
                if ((float(x) + 0.5f - cx) * (float(x) + 0.5f - cx) + (float(y) + 0.5f - cy) * (float(y) + 0.5f - cy) <=
                    r * r + 0.25f)
                    p.put(x, y, c);
    }
}

void text(Pic &p, int x, int y, std::string_view s, uint8_t c, int scale) {
    // The font draws only in colour, so into a surface of its own first.
    Surface surface;
    const int width = int(font::length(s)) * font::kAdvance * scale + scale;
    surface.create(width, font::kLineHeight * scale, PixelFormat::kRGBA32);
    font::drawText(surface, 0, 0, s, Color{255, 255, 255}, scale);
    for (int sy = 0; sy < surface.h; ++sy)
        for (int sx = 0; sx < surface.w; ++sx)
            if (surface.row(sy)[sx * 4] > 127)
                p.put(x + sx, y + sy, c);
}

} // namespace reluva::strata::paint
