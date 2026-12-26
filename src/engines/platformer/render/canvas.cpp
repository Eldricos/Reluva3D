// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/platformer/render/canvas.h"

#include "graphics/font.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::platformer::canvas {

namespace {

void put(Surface &s, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= s.w || y >= s.h || s.format != PixelFormat::kRGBA32)
        return;
    uint8_t *p = s.row(y) + size_t(x) * 4;
    p[0] = c.r;
    p[1] = c.g;
    p[2] = c.b;
    p[3] = 255;
}

} // namespace

void fill(Surface &s, int x, int y, int w, int h, Color c) {
    if (s.format != PixelFormat::kRGBA32)
        return;
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    for (int py = y0; py < y1; ++py) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; ++px, p += 4) {
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    }
}

void shade(Surface &s, int x, int y, int w, int h, Color c, int alpha) {
    if (s.format != PixelFormat::kRGBA32)
        return;
    const int x0 = std::max(x, 0);
    const int y0 = std::max(y, 0);
    const int x1 = std::min(x + w, s.w);
    const int y1 = std::min(y + h, s.h);
    const int a = std::clamp(alpha, 0, 255);
    for (int py = y0; py < y1; ++py) {
        uint8_t *p = s.row(py) + size_t(x0) * 4;
        for (int px = x0; px < x1; ++px, p += 4) {
            p[0] = uint8_t((p[0] * (255 - a) + c.r * a) / 255);
            p[1] = uint8_t((p[1] * (255 - a) + c.g * a) / 255);
            p[2] = uint8_t((p[2] * (255 - a) + c.b * a) / 255);
        }
    }
}

void frame(Surface &s, int x, int y, int w, int h, Color c) {
    fill(s, x, y, w, 1, c);
    fill(s, x, y + h - 1, w, 1, c);
    fill(s, x, y, 1, h, c);
    fill(s, x + w - 1, y, 1, h, c);
}

void line(Surface &s, int x0, int y0, int x1, int y1, Color c) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        put(s, x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        const int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            x0 += sx;
        }
        if (twice <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void picture(Surface &s, const image::Image &img, int sx, int sy, int w, int h, int x, int y, bool flip, int scale,
             int shrink, Color (*recolor)(Color)) {
    if (s.format != PixelFormat::kRGBA32 || scale < 1 || shrink < 1)
        return;
    // Shrunk, a pixel of each `shrink` x `shrink` is drawn, at x + px / shrink.
    for (int py = 0; py < h; py += shrink) {
        const int iy = sy + py;
        if (iy < 0 || iy >= img.h)
            continue;
        for (int px = 0; px < w; px += shrink) {
            const int ix = sx + (flip ? w - 1 - px : px);
            if (ix < 0 || ix >= img.w)
                continue;
            const uint8_t *src = img.pixel(ix, iy);
            if (src[3] < 128)
                continue;
            const Color c = recolor ? recolor({src[0], src[1], src[2]}) : Color{src[0], src[1], src[2]};
            if (shrink > 1)
                put(s, x + px / shrink, y + py / shrink, c);
            else if (scale == 1)
                put(s, x + px, y + py, c);
            else
                fill(s, x + px * scale, y + py * scale, scale, scale, c);
        }
    }
}

void faded(Surface &s, const image::Image &img, int sx, int sy, int w, int h, int x, int y, int shown) {
    if (s.format != PixelFormat::kRGBA32)
        return;
    // An ordered dither: each pixel's place in its 2 x 2 says from which step it's gone.
    static const int kOrder[4] = {0, 2, 3, 1};
    for (int py = 0; py < h; ++py) {
        const int iy = sy + py;
        if (iy < 0 || iy >= img.h)
            continue;
        for (int px = 0; px < w; ++px) {
            const int ix = sx + px;
            if (ix < 0 || ix >= img.w || kOrder[((y + py) & 1) * 2 + ((x + px) & 1)] >= shown)
                continue;
            const uint8_t *src = img.pixel(ix, iy);
            if (src[3] >= 128)
                put(s, x + px, y + py, {src[0], src[1], src[2]});
        }
    }
}

int text(Surface &s, int x, int y, std::string_view utf8, Color c, int scale) {
    return font::drawText(s, x, y, utf8, c, scale);
}

int shadowText(Surface &s, int x, int y, std::string_view utf8, Color c, int scale) {
    font::drawText(s, x + scale, y + scale, utf8, {0, 0, 0}, scale);
    return font::drawText(s, x, y, utf8, c, scale);
}

int textWidth(std::string_view utf8, int scale) {
    return int(font::length(utf8)) * font::kAdvance * scale;
}

void panel(Surface &s, int x, int y, int w, int h) {
    fill(s, x, y, w, h, {0, 0, 0});
    fill(s, x + 1, y + 1, w - 2, h - 2, {170, 170, 170});
    fill(s, x + 3, y + 3, w - 6, h - 6, {0, 0, 170});
    frame(s, x + 2, y + 2, w - 4, h - 4, {255, 255, 255});
}

} // namespace reluva::platformer::canvas
