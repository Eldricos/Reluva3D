// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/canvas.h"

#include "common/maths.h"

#include "graphics/draw.h"
#include "graphics/standard_fonts.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata {

namespace {

inline void blend(uint8_t *px, Rgba c) {
    if (c.a == 255) {
        px[0] = c.r;
        px[1] = c.g;
        px[2] = c.b;
        px[3] = 255;
        return;
    }
    const int a = c.a;
    px[0] = uint8_t((c.r * a + px[0] * (255 - a)) / 255);
    px[1] = uint8_t((c.g * a + px[1] * (255 - a)) / 255);
    px[2] = uint8_t((c.b * a + px[2] * (255 - a)) / 255);
    px[3] = 255;
}

} // namespace

Error Canvas::init() {
    if (Error e = ttf::loadStandardFont(ttf::StandardFont::kArial, _regular))
        return e;
    return ttf::loadStandardFont(ttf::StandardFont::kArialBold, _bold);
}

void Canvas::fill(int x, int y, int w, int h, Rgba c) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(_s->w, x + w);
    const int y1 = std::min(_s->h, y + h);
    for (int row = y0; row < y1; ++row) {
        uint8_t *p = _s->row(row) + x0 * 4;
        for (int col = x0; col < x1; ++col, p += 4)
            blend(p, c);
    }
}

void Canvas::frame(int x, int y, int w, int h, Rgba c, int thickness) {
    fill(x, y, w, thickness, c);
    fill(x, y + h - thickness, w, thickness, c);
    fill(x, y + thickness, thickness, h - thickness * 2, c);
    fill(x + w - thickness, y + thickness, thickness, h - thickness * 2, c);
}

void Canvas::line(float x0, float y0, float x1, float y1, Rgba c) {
    // Cut to the screen first (Liang and Barsky's way), so a long line far off it costs nothing.
    float t0 = 0;
    float t1 = 1;
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float p[4] = {-dx, dx, -dy, dy};
    const float q[4] = {x0, float(_s->w - 1) - x0, y0, float(_s->h - 1) - y0};
    for (int i = 0; i < 4; ++i) {
        if (p[i] == 0) {
            if (q[i] < 0)
                return;
            continue;
        }
        const float t = q[i] / p[i];
        if (p[i] < 0)
            t0 = std::max(t0, t);
        else
            t1 = std::min(t1, t);
    }
    if (t0 > t1)
        return;
    x1 = x0 + dx * t1;
    y1 = y0 + dy * t1;
    x0 += dx * t0;
    y0 += dy * t0;
    const float cdx = x1 - x0;
    const float cdy = y1 - y0;
    const int steps = int(std::max(std::fabs(cdx), std::fabs(cdy))) + 1;
    for (int i = 0; i <= steps; ++i) {
        const float t = float(i) / float(steps);
        const int x = int(std::floor(x0 + cdx * t));
        const int y = int(std::floor(y0 + cdy * t));
        if (x >= 0 && y >= 0 && x < _s->w && y < _s->h)
            blend(_s->row(y) + x * 4, c);
    }
}

void Canvas::disc(float cx, float cy, float r, Rgba c, bool outline) {
    const int y0 = int(std::floor(cy - r));
    const int y1 = int(std::ceil(cy + r));
    for (int y = y0; y <= y1; ++y)
        for (int x = int(std::floor(cx - r)); x <= int(std::ceil(cx + r)); ++x) {
            const float d = std::sqrt((float(x) + 0.5f - cx) * (float(x) + 0.5f - cx) +
                                      (float(y) + 0.5f - cy) * (float(y) + 0.5f - cy));
            const bool in = outline ? std::fabs(d - r) < 0.7f : d <= r;
            if (in && x >= 0 && y >= 0 && x < _s->w && y < _s->h)
                blend(_s->row(y) + x * 4, c);
        }
}

int Canvas::text(int x, int y, std::string_view s, float size, Rgba c, bool bold) {
    return (bold ? _bold : _regular).draw(*_s, x, y, s, size, {c.r, c.g, c.b}, c.a);
}

void Canvas::centred(int x, int y, std::string_view s, float size, Rgba c, bool bold) {
    text(x - textWidth(s, size, bold) / 2, y, s, size, c, bold);
}

int Canvas::shadowed(int x, int y, std::string_view s, float size, Rgba c, bool bold) {
    const int off = std::max(1, int(size / 14));
    text(x + off, y + off, s, size, {0, 0, 0, uint8_t(c.a * 3 / 4)}, bold);
    return text(x, y, s, size, c, bold);
}

int Canvas::textWidth(std::string_view s, float size, bool bold) {
    return (bold ? _bold : _regular).width(s, size);
}

int Canvas::lineHeight(float size) const {
    return _regular.lineHeight(size);
}

std::vector<std::string> Canvas::wrap(std::string_view s, float size, int w, bool bold) {
    return (bold ? _bold : _regular).wrap(s, size, w);
}

void Canvas::picture(const Frame &frame, const Palette &palette, int x, int y, int scale, Rgba tint, int brightness) {
    // Each step of brightness takes a tenth off the curve's power: at 4, a quarter of full comes out at 44%.
    std::array<uint8_t, 256> gamma{};
    const double power = 1 - 0.1 * std::clamp(brightness, 0, kMaxBrightness);
    for (int v = 0; v < 256; ++v)
        gamma[size_t(v)] = uint8_t(255 * maths::pow(v / 255.0, power) + 0.5);
    // The palette through the brightness and the tint, once.
    std::array<std::array<uint8_t, 4>, 256> lut{};
    const int a = tint.a;
    for (int i = 0; i < 256; ++i) {
        Color c = palette.colors()[size_t(i)];
        c = {gamma[c.r], gamma[c.g], gamma[c.b]};
        lut[size_t(i)] = {uint8_t((c.r * (255 - a) + tint.r * a) / 255), uint8_t((c.g * (255 - a) + tint.g * a) / 255),
                          uint8_t((c.b * (255 - a) + tint.b * a) / 255), 255};
    }
    for (int row = 0; row < frame.h; ++row) {
        const uint8_t *src = frame.px.data() + size_t(row) * size_t(frame.w);
        for (int sy = 0; sy < scale; ++sy) {
            const int dy = y + row * scale + sy;
            if (dy < 0 || dy >= _s->h)
                continue;
            uint8_t *dst = _s->row(dy);
            for (int col = 0; col < frame.w; ++col) {
                const auto &c = lut[src[col]];
                for (int sx = 0; sx < scale; ++sx) {
                    const int dx = x + col * scale + sx;
                    if (dx >= 0 && dx < _s->w)
                        std::copy(c.begin(), c.end(), dst + dx * 4);
                }
            }
        }
    }
}

void Canvas::sprite(const SpriteFrame &f, const Palette &palette, int x, int y, float scale, int level) {
    const uint8_t *shade = palette.shade(level);
    const float x0 = float(x) - float(f.originX) * scale;
    const float y0 = float(y) - float(f.originY) * scale;
    const int cStart = std::max(0, int(std::floor(x0)));
    const int cEnd = std::min(_s->w, int(std::ceil(x0 + float(f.w) * scale)));
    const int rStart = std::max(0, int(std::floor(y0)));
    const int rEnd = std::min(_s->h, int(std::ceil(y0 + float(f.h) * scale)));
    for (int col = cStart; col < cEnd; ++col) {
        const int tx = int((float(col) + 0.5f - x0) / scale);
        if (tx < 0 || tx >= f.w)
            continue;
        for (int row = rStart; row < rEnd; ++row) {
            const int ty = int((float(row) + 0.5f - y0) / scale);
            if (ty < 0 || ty >= f.h)
                continue;
            const uint8_t c = f.px[size_t(tx * f.h + ty)];
            if (c == kTransparent)
                continue;
            const Color rgb = palette.colors()[f.fullbright ? c : shade[c]];
            uint8_t *p = _s->row(row) + col * 4;
            p[0] = rgb.r;
            p[1] = rgb.g;
            p[2] = rgb.b;
            p[3] = 255;
        }
    }
}

void Canvas::image(const image::Image &img, float x, float y, float scale, int opacity, int clipX, int clipY, int clipW,
                   int clipH) {
    if (img.w <= 0 || img.h <= 0 || scale <= 0 || opacity <= 0)
        return;
    const int x0 = std::max({0, clipX, int(std::floor(x))});
    const int y0 = std::max({0, clipY, int(std::floor(y))});
    const int x1 = std::min({_s->w, clipX + clipW, int(std::ceil(x + float(img.w) * scale))});
    const int y1 = std::min({_s->h, clipY + clipH, int(std::ceil(y + float(img.h) * scale))});
    if (x0 >= x1 || y0 >= y1)
        return;
    // Each screen column's column of the picture, worked out once for every row.
    std::vector<int> columns(size_t(x1 - x0));
    for (int col = x0; col < x1; ++col)
        columns[size_t(col - x0)] = std::clamp(int(std::floor((float(col) + 0.5f - x) / scale)), -1, img.w);
    for (int row = y0; row < y1; ++row) {
        const int iy = int(std::floor((float(row) + 0.5f - y) / scale));
        if (iy < 0 || iy >= img.h)
            continue;
        uint8_t *p = _s->row(row) + x0 * 4;
        for (int col = x0; col < x1; ++col, p += 4) {
            const int ix = columns[size_t(col - x0)];
            if (ix < 0 || ix >= img.w)
                continue;
            const uint8_t *q = img.pixel(ix, iy);
            blend(p, {q[0], q[1], q[2], uint8_t(q[3] * std::min(opacity, 255) / 255)});
        }
    }
}

void Canvas::texture(const Texture &t, const Palette &palette, int x, int y, int w, int h, uint32_t tick) {
    if (t.width <= 0 || t.height <= 0)
        return;
    const float scale = std::min(float(w) / float(t.width), float(h) / float(t.height));
    const int dw = std::max(1, int(float(t.width) * scale));
    const int dh = std::max(1, int(float(t.height) * scale));
    const int x0 = x + (w - dw) / 2;
    const int y0 = y + (h - dh) / 2;
    const uint8_t *px = t.pixels(tick);
    for (int row = std::max(0, y0); row < std::min(_s->h, y0 + dh); ++row) {
        const int ty = std::min(t.height - 1, int(float(row - y0) / scale));
        uint8_t *dst = _s->row(row);
        for (int col = std::max(0, x0); col < std::min(_s->w, x0 + dw); ++col) {
            const int tx = std::min(t.width - 1, int(float(col - x0) / scale));
            const uint8_t c = px[size_t(tx * t.height + ty)];
            if (c == kTransparent && t.masked)
                continue;
            const Color rgb = palette.colors()[c];
            uint8_t *p = dst + col * 4;
            p[0] = rgb.r;
            p[1] = rgb.g;
            p[2] = rgb.b;
            p[3] = 255;
        }
    }
}

} // namespace reluva::strata
