// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/render/panorama.h"

#include "engines/phoenixvr/formats/vr.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::phoenixvr {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kTile = 256;
constexpr int kQuads = 24;

struct Vec {
    double x;
    double y;
    double z;
};

Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
double dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// The cube's corners and the middles of its edges and faces (0x482008).
constexpr std::array<Vec, 26> kPoints{{
    {-255, 255, 255},  {0, 255, 255},  {255, 255, 255},  {-255, 255, 0},    {0, 255, 0},     {255, 255, 0},
    {-255, 255, -255}, {0, 255, -255}, {255, 255, -255}, {255, -255, 255},  {0, -255, 255},  {-255, -255, 255},
    {255, -255, 0},    {0, -255, 0},   {-255, -255, 0},  {255, -255, -255}, {0, -255, -255}, {-255, -255, -255},
    {-255, 0, 255},    {0, 0, 255},    {255, 0, 255},    {-255, 0, 0},      {255, 0, 0},     {-255, 0, -255},
    {0, 0, -255},      {255, 0, -255},
}};

// Each quad's corners, the order they're drawn in with the texture's
// (0, 1), (1, 1), (1, 0) and (0, 0) (0x482140, read last to first by
// 0x443417); quad n shows the strip's tile n.
constexpr std::array<std::array<int, 4>, kQuads> kQuadPoints{{
    {3, 4, 1, 0},     {4, 5, 2, 1},     {7, 8, 5, 4},     {6, 7, 4, 3},     {5, 22, 20, 2},   {22, 12, 9, 20},
    {25, 15, 12, 22}, {8, 25, 22, 5},   {14, 21, 18, 11}, {21, 3, 0, 18},   {23, 6, 3, 21},   {17, 23, 21, 14},
    {12, 13, 10, 9},  {13, 14, 11, 10}, {16, 17, 14, 13}, {15, 16, 13, 12}, {18, 19, 10, 11}, {19, 20, 9, 10},
    {1, 2, 20, 19},   {0, 1, 19, 18},   {23, 24, 7, 6},   {24, 25, 8, 7},   {16, 15, 25, 24}, {17, 16, 24, 23},
}};

// A quad as a texture's frame: its (0, 0) corner and the steps to s = 1
// and t = 1, each divided by its length squared, for dot products.
struct Frame {
    Vec origin;
    Vec s;
    Vec t;
};

const std::array<Frame, kQuads> &frames() {
    static const std::array<Frame, kQuads> kFrames = [] {
        std::array<Frame, kQuads> f{};
        for (int q = 0; q < kQuads; ++q) {
            const auto &p = kQuadPoints[size_t(q)];
            const Vec origin = kPoints[size_t(p[3])];
            Vec s = kPoints[size_t(p[2])] - origin;
            Vec t = kPoints[size_t(p[0])] - origin;
            const double ss = dot(s, s);
            const double tt = dot(t, t);
            f[size_t(q)] = {origin, {s.x / ss, s.y / ss, s.z / ss}, {t.x / tt, t.y / tt, t.z / tt}};
        }
        return f;
    }();
    return kFrames;
}

// Rotates about the x, y or z axis by `a` radians, right-handed, as glRotatef does.
Vec rotateX(Vec v, double a) {
    return {v.x, v.y * std::cos(a) - v.z * std::sin(a), v.y * std::sin(a) + v.z * std::cos(a)};
}
Vec rotateY(Vec v, double a) {
    return {v.x * std::cos(a) + v.z * std::sin(a), v.y, -v.x * std::sin(a) + v.z * std::cos(a)};
}
Vec rotateZ(Vec v, double a) {
    return {v.x * std::cos(a) - v.y * std::sin(a), v.x * std::sin(a) + v.y * std::cos(a), v.z};
}

// The game's model view (0x443d8a): z by the roll, x by 90° less the
// pitch, y by the yaw, then x by -90°. Its inverse takes an eye's ray to
// the cube's space.
Vec toCube(const ViewAngles &view, Vec eye) {
    Vec v = rotateZ(eye, -view.roll);
    v = rotateX(v, view.pitch - kPi / 2);
    v = rotateY(v, -view.yaw);
    return rotateX(v, kPi / 2);
}

// The model view itself, from the cube's space to the eye's.
Vec toEye(const ViewAngles &view, Vec cube) {
    Vec v = rotateX(cube, -kPi / 2);
    v = rotateY(v, view.yaw);
    v = rotateX(v, kPi / 2 - view.pitch);
    return rotateZ(v, view.roll);
}

// gluPerspective's half height at distance 1 (0x443d6f: the zoom times 48.128...).
double halfHeight(const ViewAngles &view) {
    const double fovy = double(view.fov) * 48.12845230102539 * kPi / 180.0;
    return std::tan(fovy / 2);
}

Vec eyeRay(const ViewAngles &view, int width, int height, double x, double y) {
    const double h = halfHeight(view);
    const double w = h * double(width) / double(height);
    return {(2 * x / width - 1) * w, (1 - 2 * y / height) * h, -1};
}

// A texel of tile `tile`, its coordinates clamped to the tile.
const uint8_t *texel(const image::Image &strip, int tile, int u, int v) {
    u = std::clamp(u, 0, kTile - 1);
    v = std::clamp(v, 0, kTile - 1);
    return strip.pixel(u, tile * kTile + v);
}

void sample(const image::Image &strip, Vec d, uint8_t *out) {
    // Onto the cube's surface, then the quad it lands in.
    const double m = std::max({std::abs(d.x), std::abs(d.y), std::abs(d.z)});
    const Vec p{d.x * 255 / m, d.y * 255 / m, d.z * 255 / m};
    const auto &f = frames();
    int quad = -1;
    double s = 0;
    double t = 0;
    for (int q = 0; q < kQuads; ++q) {
        const Vec r = p - f[size_t(q)].origin;
        const double qs = dot(r, f[size_t(q)].s);
        const double qt = dot(r, f[size_t(q)].t);
        // On the quad's plane, and inside it.
        const Vec n{f[size_t(q)].s.y * f[size_t(q)].t.z - f[size_t(q)].s.z * f[size_t(q)].t.y,
                    f[size_t(q)].s.z * f[size_t(q)].t.x - f[size_t(q)].s.x * f[size_t(q)].t.z,
                    f[size_t(q)].s.x * f[size_t(q)].t.y - f[size_t(q)].s.y * f[size_t(q)].t.x};
        if (std::abs(dot(r, n)) > 1e-9 || qs < -1e-9 || qs > 1 + 1e-9 || qt < -1e-9 || qt > 1 + 1e-9)
            continue;
        quad = q;
        s = qs;
        t = qt;
        break;
    }
    if (quad < 0) {
        out[0] = out[1] = out[2] = 0;
        out[3] = 255;
        return;
    }
    // GL_LINEAR: the four texels round the point, a texel's middle at
    // (i + 0.5) / 256; GL_CLAMP keeps to the tile.
    const double u = s * kTile - 0.5;
    const double v = t * kTile - 0.5;
    const int u0 = int(std::floor(u));
    const int v0 = int(std::floor(v));
    const double fu = u - u0;
    const double fv = v - v0;
    const uint8_t *a = texel(strip, quad, u0, v0);
    const uint8_t *b = texel(strip, quad, u0 + 1, v0);
    const uint8_t *c = texel(strip, quad, u0, v0 + 1);
    const uint8_t *e = texel(strip, quad, u0 + 1, v0 + 1);
    for (int i = 0; i < 3; ++i) {
        const double top = a[i] + (b[i] - a[i]) * fu;
        const double bottom = c[i] + (e[i] - c[i]) * fu;
        out[i] = uint8_t(std::lround(top + (bottom - top) * fv));
    }
    out[3] = 255;
}

} // namespace

void drawPanorama(const image::Image &strip, const ViewAngles &view, Surface &out) {
    if (strip.w != kPanoramaWidth || strip.h != kPanoramaHeight)
        return;
    for (int y = 0; y < out.h; ++y) {
        uint8_t *row = out.row(y);
        for (int x = 0; x < out.w; ++x)
            sample(strip, toCube(view, eyeRay(view, out.w, out.h, x + 0.5, y + 0.5)), row + x * 4);
    }
}

void viewDirection(const ViewAngles &view, int width, int height, float x, float y, float &yaw, float &pitch) {
    const Vec d = toCube(view, eyeRay(view, width, height, x, y));
    double a = std::atan2(d.x, d.y);
    if (a < 0)
        a += 2 * kPi;
    yaw = float(a);
    // acos of -z, as 0x44b3a5 has it: 0 down, π up.
    pitch = float(std::acos(std::clamp(-d.z / std::sqrt(dot(d, d)), -1.0, 1.0)));
}

bool screenPoint(const ViewAngles &view, int width, int height, float yaw, float pitch, float &x, float &y) {
    const Vec d{std::sin(yaw) * std::sin(pitch), std::cos(yaw) * std::sin(pitch), -std::cos(pitch)};
    const Vec e = toEye(view, d);
    if (e.z >= 0)
        return false;
    const double h = halfHeight(view);
    const double w = h * double(width) / double(height);
    x = float((e.x / -e.z / w + 1) * width / 2);
    y = float((1 - e.y / -e.z / h) * height / 2);
    return true;
}

} // namespace reluva::phoenixvr
