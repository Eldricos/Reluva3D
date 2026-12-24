// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <vector>

namespace reluva::soft3d {

/** A vertex after projection to the screen. */
struct ScreenVertex {
    // pixels; pixel centres are at +0.5
    float x;
    float y;
    float invZ; // 1 / view-space depth: larger is nearer
    // texture coordinates
    float u;
    float v;
    float s = 1; // light level, interpolated for smooth shading
    // a colour to light by, each channel 0 to 1, interpolated as the light
    float r = 1;
    float g = 1;
    float b = 1;
};

/**
 * Software triangle rasteriser with a depth buffer, drawing into an RGBA32
 * surface. A top-left fill rule draws each pixel of a shared edge once, and
 * texture coordinates (and light levels) are interpolated with perspective
 * correction.
 */
class Rasterizer {
public:
    /** Starts drawing into `target`, which must outlive the drawing, with the depth buffer cleared. */
    void begin(Surface &target) {
        _target = &target;
        _depth.assign(size_t(target.w) * size_t(target.h), 0.0f);
    }

    /**
     * Draws a triangle of either winding, nearer than what's drawn.
     * shade(u, v, rgba), shade(u, v, light, rgba), shade(x, y, u, v,
     * light, rgba) for one that needs the pixel's place, or shade(x, y, u,
     * v, light, r, g, b, rgba) with the colour too, sets the pixel's colour
     * (4 bytes, R G B A; it may blend with what's there) and returns whether to
     * record its depth: false for a transparent or translucent texel, so it
     * doesn't hide faces drawn later.
     */
    template<typename Shade>
    void drawTriangle(const ScreenVertex &a, const ScreenVertex &b, const ScreenVertex &c, Shade &&shade) {
        const ScreenVertex *v0 = &a;
        const ScreenVertex *v1 = &b;
        const ScreenVertex *v2 = &c;
        float area = edge(*v0, *v1, v2->x, v2->y);
        if (area == 0 || !std::isfinite(area))
            return;
        if (area < 0) {
            std::swap(v1, v2);
            area = -area;
        }
        const int w = _target->w;
        const int h = _target->h;
        const int x0 = std::max(0, int(std::floor(std::min({v0->x, v1->x, v2->x}))));
        const int x1 = std::min(w - 1, int(std::ceil(std::max({v0->x, v1->x, v2->x}))));
        const int y0 = std::max(0, int(std::floor(std::min({v0->y, v1->y, v2->y}))));
        const int y1 = std::min(h - 1, int(std::ceil(std::max({v0->y, v1->y, v2->y}))));
        const bool tl0 = topLeft(*v1, *v2);
        const bool tl1 = topLeft(*v2, *v0);
        const bool tl2 = topLeft(*v0, *v1);
        const float inv = 1.0f / area;
        for (int y = y0; y <= y1; ++y) {
            const float py = float(y) + 0.5f;
            uint8_t *row = _target->row(y);
            float *depthRow = &_depth[size_t(y) * size_t(w)];
            for (int x = x0; x <= x1; ++x) {
                const float px = float(x) + 0.5f;
                const float w0 = edge(*v1, *v2, px, py);
                const float w1 = edge(*v2, *v0, px, py);
                const float w2 = edge(*v0, *v1, px, py);
                if (w0 < 0 || w1 < 0 || w2 < 0 || (w0 == 0 && !tl0) || (w1 == 0 && !tl1) || (w2 == 0 && !tl2))
                    continue;
                const float b0 = w0 * inv;
                const float b1 = w1 * inv;
                const float b2 = w2 * inv;
                const float invZ = b0 * v0->invZ + b1 * v1->invZ + b2 * v2->invZ;
                if (invZ <= depthRow[x])
                    continue;
                const float u = (b0 * v0->u * v0->invZ + b1 * v1->u * v1->invZ + b2 * v2->u * v2->invZ) / invZ;
                const float v = (b0 * v0->v * v0->invZ + b1 * v1->v * v1->invZ + b2 * v2->v * v2->invZ) / invZ;
                bool opaque;
                auto at = [&](float ScreenVertex::*f) {
                    return (b0 * v0->*f * v0->invZ + b1 * v1->*f * v1->invZ + b2 * v2->*f * v2->invZ) / invZ;
                };
                if constexpr (std::is_invocable_v<Shade, int, int, float, float, float, float, float, float,
                                                  uint8_t *>) {
                    opaque = shade(x, y, u, v, at(&ScreenVertex::s), at(&ScreenVertex::r), at(&ScreenVertex::g),
                                   at(&ScreenVertex::b), row + x * 4);
                } else if constexpr (std::is_invocable_v<Shade, int, int, float, float, float, uint8_t *>) {
                    const float light = (b0 * v0->s * v0->invZ + b1 * v1->s * v1->invZ + b2 * v2->s * v2->invZ) / invZ;
                    opaque = shade(x, y, u, v, light, row + x * 4);
                } else if constexpr (std::is_invocable_v<Shade, float, float, float, uint8_t *>) {
                    const float light = (b0 * v0->s * v0->invZ + b1 * v1->s * v1->invZ + b2 * v2->s * v2->invZ) / invZ;
                    opaque = shade(u, v, light, row + x * 4);
                } else {
                    opaque = shade(u, v, row + x * 4);
                }
                if (opaque)
                    depthRow[x] = invZ;
            }
        }
    }

    /**
     * The depth drawn at a pixel, as 1 / view-space depth (larger is
     * nearer); 0 where nothing is, or off the surface.
     */
    float depthAt(int x, int y) const {
        if (!_target || x < 0 || y < 0 || x >= _target->w || y >= _target->h)
            return 0;
        return _depth[size_t(y) * size_t(_target->w) + size_t(x)];
    }

private:
    // Twice the signed area of (p, q, (x, y)); its gradient points into the
    // triangle when the triangle's area is positive.
    static float edge(const ScreenVertex &p, const ScreenVertex &q, float x, float y) {
        return (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x);
    }
    // With y pointing down: a top edge is horizontal with the inside below it,
    // a left edge has the inside to its right.
    static bool topLeft(const ScreenVertex &p, const ScreenVertex &q) {
        const float dx = q.x - p.x;
        const float dy = q.y - p.y;
        return dy < 0 || (dy == 0 && dx > 0);
    }

    Surface *_target = nullptr;
    std::vector<float> _depth;
};

} // namespace reluva::soft3d
