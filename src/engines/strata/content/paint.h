// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/palette.h"

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::strata::paint {

/** A picture of palette indices being painted, row by row; coordinates wrap around its edges. */
struct Pic {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> px;

    /** A w x h picture, every pixel `fill`. */
    Pic(int width, int height, uint8_t fill = kTransparent) : w(width), h(height), px(size_t(width * height), fill) {}
    /** The pixel at (x, y), wrapped into the picture. */
    uint8_t &at(int x, int y) {
        x = ((x % w) + w) % w;
        y = ((y % h) + h) % h;
        return px[size_t(y * w + x)];
    }
    /** The pixel at (x, y), or nothing when outside (for sprites, which don't wrap). */
    void put(int x, int y, uint8_t c) {
        if (x >= 0 && y >= 0 && x < w && y < h)
            px[size_t(y * w + x)] = c;
    }
};

/** A number from 0 up to 1 for a point and a seed, the same everywhere. */
float hash(int x, int y, uint32_t seed);

/**
 * Smooth noise from 0 to 1, repeating every `period` lattice cells of
 * `cell` pixels each, so a texture of period x cell pixels tiles.
 */
float valueNoise(float x, float y, float cell, int period, uint32_t seed);

/** Octaves of valueNoise, each half the cell of the last, summed to 0-1. */
float fbm(float x, float y, float cell, int period, int octaves, uint32_t seed);

/**
 * The index of a shade of `ramp` for a shade given as a fraction
 * (0-15), dithered by position so gradients don't band.
 */
uint8_t shade(Ramp ramp, float shade, int x, int y);

/** A filled rectangle, x0 to x1 and y0 to y1 inside, of `c`. */
void rect(Pic &p, int x0, int y0, int x1, int y1, uint8_t c);

/** A filled circle (or ellipse) centred at (cx, cy), shaded by `f`(dx, dy) where dx, dy run -1 to 1. */
template<typename F>
void ellipse(Pic &p, float cx, float cy, float rx, float ry, F f) {
    for (int y = int(cy - ry - 1); y <= int(cy + ry + 1); ++y)
        for (int x = int(cx - rx - 1); x <= int(cx + rx + 1); ++x) {
            const float dx = (float(x) + 0.5f - cx) / rx;
            const float dy = (float(y) + 0.5f - cy) / ry;
            if (dx * dx + dy * dy <= 1)
                p.put(x, y, f(dx, dy));
        }
}

/** A filled convex or concave polygon (even-odd), shaded by `f`(x, y). */
template<typename F>
void polygon(Pic &p, const float *xy, int points, F f) {
    float minY = 1e9f;
    float maxY = -1e9f;
    for (int i = 0; i < points; ++i) {
        minY = xy[i * 2 + 1] < minY ? xy[i * 2 + 1] : minY;
        maxY = xy[i * 2 + 1] > maxY ? xy[i * 2 + 1] : maxY;
    }
    for (int y = int(minY); y <= int(maxY); ++y) {
        const float sy = float(y) + 0.5f;
        float xs[16];
        int n = 0;
        for (int i = 0; i < points && n < 16; ++i) {
            const float ax = xy[i * 2];
            const float ay = xy[i * 2 + 1];
            const float bx = xy[((i + 1) % points) * 2];
            const float by = xy[((i + 1) % points) * 2 + 1];
            if ((ay > sy) != (by > sy))
                xs[n++] = ax + (sy - ay) * (bx - ax) / (by - ay);
        }
        for (int i = 1; i < n; ++i)
            for (int j = i; j > 0 && xs[j - 1] > xs[j]; --j)
                std::swap(xs[j - 1], xs[j]);
        for (int i = 0; i + 1 < n; i += 2)
            for (int x = int(xs[i] + 0.5f); x < int(xs[i + 1] + 0.5f); ++x)
                p.put(x, y, f(x, y));
    }
}

/** A line of `c`, `width` pixels thick, from (x0, y0) to (x1, y1). */
void line(Pic &p, float x0, float y0, float x1, float y1, float width, uint8_t c);

/**
 * Text in the built-in font, its top left at (x, y), each of its pixels
 * `scale` square, in `c`.
 */
void text(Pic &p, int x, int y, std::string_view s, uint8_t c, int scale = 1);

} // namespace reluva::strata::paint
