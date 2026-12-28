// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/render/panorama.h"

#include "common/maths.h"
#include "engines/phoenixvr/formats/vr.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

// The arithmetic follows game.exe's x87 code at the 53-bit precision
// Windows sets: a value the code keeps on the FPU's stack is a double here,
// one it stores is a float, so the same texels land on the same pixels.

namespace reluva::phoenixvr {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kHalfPi = 1.57079637f; // 0x476430
constexpr int kTile = 256;

// A point's clip codes, a bit for each side of the view it's on the inside of (0x44ee20).
constexpr int kNear = 1;
constexpr int kLeft = 2;
constexpr int kRight = 4;
constexpr int kTop = 8;
constexpr int kBottom = 0x10;
constexpr int kAll = 0x1f;

// A tile's texture runs from half a texel in to 254.5 texels, in 8.8 (0x47655c, 0x476558).
constexpr float kTexNear = 128;
constexpr float kTexFar = 65152;

// A quad clipped by the near plane and the four sides has at most nine corners.
constexpr int kMaxCorners = 9;

struct Point {
    int x;
    int y;
    int z;
};

// The cube's corners and the middles of its edges and faces (0x481d50).
constexpr std::array<Point, 26> kPoints{{
    {-255, 255, 255},  {0, 255, 255},  {255, 255, 255},  {-255, 255, 0},    {0, 255, 0},     {255, 255, 0},
    {-255, 255, -255}, {0, 255, -255}, {255, 255, -255}, {255, -255, 255},  {0, -255, 255},  {-255, -255, 255},
    {255, -255, 0},    {0, -255, 0},   {-255, -255, 0},  {255, -255, -255}, {0, -255, -255}, {-255, -255, -255},
    {-255, 0, 255},    {0, 0, 255},    {255, 0, 255},    {-255, 0, 0},      {255, 0, 0},     {-255, 0, -255},
    {0, 0, -255},      {255, 0, -255},
}};

// Each quad's corners, its texture's (0.5, 0.5), (254.5, 0.5), (254.5,
// 254.5) and (0.5, 254.5) texels (0x481e88); quad n shows the strip's tile n.
constexpr std::array<std::array<int, 4>, 24> kQuadPoints{{
    {0, 1, 4, 3},     {1, 2, 5, 4},     {4, 5, 8, 7},     {3, 4, 7, 6},     {2, 20, 22, 5},   {20, 9, 12, 22},
    {22, 12, 15, 25}, {5, 22, 25, 8},   {11, 18, 21, 14}, {18, 0, 3, 21},   {21, 3, 6, 23},   {14, 21, 23, 17},
    {9, 10, 13, 12},  {10, 11, 14, 13}, {13, 14, 17, 16}, {12, 13, 16, 15}, {11, 10, 19, 18}, {10, 9, 20, 19},
    {19, 20, 2, 1},   {18, 19, 1, 0},   {6, 7, 24, 23},   {7, 8, 25, 24},   {24, 25, 15, 16}, {23, 24, 16, 17},
}};

/** A row vector's 3 x 3 matrix, v · m, row by row. */
using Matrix = std::array<float, 9>;

/** The camera of the drawers' base (0x44b0b0) for a view of a size (0x44b180). */
struct Camera {
    Matrix toView{};   // the turn, then x and y scaled by the zoom (+0x3c)
    Matrix fromView{}; // the turn alone, the other way (+0x6c)
    float halfWidth = 0;
    float halfHeight = 0;
    float depth = 0; // how far the screen is, in pixels (+0x9c)
    float width = 0;
    float height = 0;
};

Camera makeCamera(const ViewAngles &view, int width, int height) {
    Camera c;
    c.width = float(width);
    c.height = float(height);
    c.halfWidth = c.width * 0.5f;
    c.halfHeight = c.height * 0.5f;
    const float t = float(maths::tan(double(view.fov) * 0.5));
    const float scaleX = float(1.0 / double(t));
    const float scaleY = float(double(c.width) / (double(t) * double(c.height)));
    c.depth = float(double(c.halfWidth) / double(t));

    // The turn by the yaw less π/2, the pitch and the roll (0x457a50).
    const float a = float(double(view.yaw) - double(kHalfPi));
    const double sa = maths::sin(double(a));
    const double cc = maths::cos(double(view.roll));
    const float ca = float(maths::cos(double(a)));
    const double cbd = maths::cos(double(view.pitch));
    const float cb = float(cbd);
    const double p = cbd * double(ca);
    const float sc = float(maths::sin(double(view.roll)));
    const double sbd = maths::sin(double(view.pitch));
    const float sb = float(sbd);
    const double q = double(cb) * sa;
    Matrix r{};
    r[0] = float(-(cc * sa) - double(sc) * p);
    r[3] = float(q * double(sc) - double(ca) * cc);
    r[6] = float(-(sbd * double(sc)));
    r[1] = float(p * cc - double(sc) * sa);
    r[4] = float(-(double(sc) * double(ca)) - double(float(q)) * cc);
    r[7] = float(double(sb) * cc);
    r[2] = float(double(sb) * double(ca));
    r[5] = float(-(double(sb) * sa));
    r[8] = -cb;

    for (int i = 0; i < 9; ++i) {
        const float scale = i % 3 == 0 ? scaleX : i % 3 == 1 ? scaleY : 1.0f;
        c.toView[size_t(i)] = float(double(r[size_t(i)]) * double(scale));
        c.fromView[size_t(i)] = r[size_t(i % 3 * 3 + i / 3)];
    }
    return c;
}

struct Transformed {
    float x;
    float y;
    float z;
    double yExact; // y as the code compares it, before it's stored
};

// v · m, in 0x44ee20's order.
Transformed transform(const Matrix &m, float px, float py, float pz) {
    Transformed t{};
    t.x = float((double(m[3]) * py + double(m[6]) * pz) + double(px) * m[0]);
    t.yExact = (double(m[4]) * py + double(m[1]) * px) + double(m[7]) * pz;
    t.y = float(t.yExact);
    t.z = float((double(m[5]) * py + double(m[2]) * px) + double(m[8]) * pz);
    return t;
}

int clipCodes(const Transformed &t) {
    int codes = 0;
    if (t.z >= 1.0f)
        codes |= kNear;
    if (t.x >= -t.z)
        codes |= kLeft;
    if (t.x <= t.z)
        codes |= kRight;
    if (t.yExact <= double(t.z))
        codes |= kTop;
    if (t.yExact >= -double(t.z))
        codes |= kBottom;
    return codes;
}

/**
 * A polygon's corner: in the camera's space (x, y, z) until it's projected,
 * then on the screen (sx, sy) with w = 1 / z and u and v times w.
 */
struct Corner {
    float x = 0;
    float y = 0;
    float z = 0;
    float sx = 0;
    float sy = 0;
    float w = 0;
    float u = 0;
    float v = 0;
    int codes = 0;
};

struct Polygon {
    int count = 0;
    std::array<Corner, kMaxCorners> corners{};

    void add(const Corner &c) {
        if (count < kMaxCorners)
            corners[size_t(count++)] = c;
    }
};

// Sutherland-Hodgman, edge by edge from the first corner to the second:
// the next corner kept when both are inside, the crossing added where an
// edge goes out or comes in. `inside` takes a corner, `cross` the corner
// outside and the one inside.
template<typename Inside, typename Cross>
void clip(Polygon &p, Inside inside, Cross cross) {
    const Polygon in = p;
    p.count = 0;
    for (int i = 0; i < in.count; ++i) {
        const Corner &a = in.corners[size_t(i)];
        const Corner &b = in.corners[size_t((i + 1) % in.count)];
        const bool aIn = inside(a);
        const bool bIn = inside(b);
        if (aIn && bIn) {
            p.add(b);
        } else if (aIn) {
            p.add(cross(b, a));
        } else if (bIn) {
            p.add(cross(a, b));
            p.add(b);
        }
    }
}

// The near plane, z = 1, in the camera's space (0x44d920).
void clipNear(Polygon &p) {
    clip(
        p, [](const Corner &c) { return (c.codes & kNear) != 0; },
        [](const Corner &out, const Corner &in) {
            const float num = float(1.0 - double(out.z));
            const float den = float(1.0 / (double(in.z) - double(out.z)));
            auto lerp = [&](float o, float i) { return ((double(i) - double(o)) * num) * den + double(o); };
            Corner c;
            const double x = lerp(out.x, in.x);
            c.x = float(x);
            c.y = float(lerp(out.y, in.y));
            c.z = 1.0f;
            c.u = float(lerp(out.u, in.u));
            c.v = float(lerp(out.v, in.v));
            if (x >= -1.0)
                c.codes |= kLeft;
            if (x <= 1.0)
                c.codes |= kRight;
            if (c.y <= 1.0f)
                c.codes |= kTop;
            if (c.y >= -1.0f)
                c.codes |= kBottom;
            return c;
        });
}

// A corner of the near plane's clipping onto the screen (0x441d10).
void projectClipped(const Camera &cam, Corner &c) {
    const double w = 1.0 / double(c.z);
    c.w = float(w);
    c.sx = float((w * cam.halfWidth) * double(c.x) + cam.halfWidth);
    c.sy = float(double(cam.halfHeight) - (double(c.y) * c.w) * cam.halfHeight);
    c.u = float(double(c.u) * c.w);
    c.v = float(double(c.v) * c.w);
}

// A screen side: x (`vertical`) or y at `bound`, `bit` the inside's code.
// The sides of x round their two factors to floats, those of y don't
// (0x44dd90, 0x44e110 against 0x44e490, 0x44e780); the crossing's codes
// for the sides still to come are `codes`.
template<typename Codes>
void clipSide(Polygon &p, bool vertical, float bound, int bit, bool roundFactors, Codes codes) {
    clip(
        p, [bit](const Corner &c) { return (c.codes & bit) != 0; },
        [&](const Corner &out, const Corner &in) {
            const float outAt = vertical ? out.sx : out.sy;
            const float inAt = vertical ? in.sx : in.sy;
            double num = double(bound) - double(outAt);
            double den = 1.0 / (double(inAt) - double(outAt));
            if (roundFactors) {
                num = double(float(num));
                den = double(float(den));
            }
            auto lerp = [&](float o, float i) { return ((double(i) - double(o)) * num) * den + double(o); };
            Corner c;
            double other = 0;
            if (vertical) {
                c.sx = bound;
                other = lerp(out.sy, in.sy);
                c.sy = float(other);
            } else {
                c.sy = bound;
                other = lerp(out.sx, in.sx);
                c.sx = float(other);
            }
            c.w = float(lerp(out.w, in.w));
            c.u = float(lerp(out.u, in.u));
            c.v = float(lerp(out.v, in.v));
            c.codes = codes(other);
            return c;
        });
}

/** A row's two ends, left [0] and right [1], as the edges reach it. */
struct Edge {
    std::array<int, 2> x{};
    std::array<float, 2> u{};
    std::array<float, 2> v{};
    std::array<float, 2> w{};
};

/** Where a picture is drawn, RGBA, `width` x `height`. */
struct Target {
    uint8_t *pixels;
    int width;
    int height;
    size_t pitch;
};

// 1.5 · 2^52 added rounds to a whole number in the low 32 bits, as the span's code takes it (0x484e40).
uint32_t roundLow(double d) {
    return uint32_t(int64_t(std::nearbyint(d)));
}

// A span of `count` pixels from x of a row, its w, u · w and v · w and
// their steps a pixel (0x458ae0): u and v found exactly every 32 pixels
// and stepped in 8.8 between, the last 32's step kept for the rest. The
// texel's place is taken a pixel ahead, before the step, so each 32 after
// the first starts with the pixel the last step would have reached. A
// span starting on an odd pixel has that one first, on its own.
void drawSpan(uint8_t *row, int x, int count, double w, double u, double v, float dw, float du, float dv,
              const uint8_t *tile) {
    auto place = [](uint32_t uu, uint32_t vv) { return size_t((vv >> 8) & 0xff) * kTile + ((uu >> 8) & 0xff); };
    auto put = [&](size_t at) { std::memcpy(row + size_t(x++) * 4, tile + at * 4, 4); };
    if (x & 1) {
        const double z = 1.0 / w;
        put(place(roundLow(u * z), roundLow(v * z)));
        if (--count == 0)
            return;
        w += dw;
        u += du;
        v += dv;
    }
    const float dw32 = dw * 32;
    const float du32 = du * 32;
    const float dv32 = dv * 32;
    double z = 1.0 / w;
    uint32_t uu = roundLow(u * z);
    uint32_t vv = roundLow(v * z);
    w += dw32;
    u += du32;
    v += dv32;
    z = 1.0 / w;
    uint32_t nextU = roundLow(u * z);
    uint32_t nextV = roundLow(v * z);
    uint32_t stepU = uint32_t(int32_t(nextU - uu) >> 5);
    uint32_t stepV = uint32_t(int32_t(nextV - vv) >> 5);
    size_t at = place(uu, vv);
    uu += stepU;
    vv += stepV;
    for (; count >= 32; count -= 32) {
        for (int i = 0; i < 32; ++i) {
            put(at);
            at = place(uu, vv);
            uu += stepU;
            vv += stepV;
        }
        uu = nextU;
        vv = nextV;
        w += dw32;
        u += du32;
        v += dv32;
        z = 1.0 / w;
        nextU = roundLow(u * z);
        nextV = roundLow(v * z);
        stepU = uint32_t(int32_t(nextU - uu) >> 5);
        stepV = uint32_t(int32_t(nextV - vv) >> 5);
    }
    for (; count > 0; --count) {
        put(at);
        at = place(uu, vv);
        uu += stepU;
        vv += stepV;
    }
}

// One of a polygon's edge chains, from corner a to b, onto the rows it
// crosses (0x44ea10): x in 16.16 from the corner's, truncated, with no step
// to the row's middle.
void walkEdge(const Polygon &p, const std::array<int, kMaxCorners> &rows, int a, int b, int side,
              std::vector<Edge> &edges) {
    const Corner &ca = p.corners[size_t(a)];
    const Corner &cb = p.corners[size_t(b)];
    const int dy = rows[size_t(b)] - rows[size_t(a)];
    if (dy <= 0)
        return;
    const double inv = 1.0 / dy;
    int x = int(double(ca.sx) * 65536.0);
    const int dx = int(((double(cb.sx) - double(ca.sx)) * inv) * 65536.0);
    const float du = float((double(cb.u) - double(ca.u)) * inv);
    const float dv = float((double(cb.v) - double(ca.v)) * inv);
    const float dw = float((double(cb.w) - double(ca.w)) * inv);
    double u = ca.u;
    double v = ca.v;
    double w = ca.w;
    for (int r = rows[size_t(a)]; r < rows[size_t(b)]; ++r) {
        if (r >= 0 && size_t(r) < edges.size()) {
            Edge &e = edges[size_t(r)];
            e.x[size_t(side)] = x >> 16;
            e.u[size_t(side)] = float(u);
            e.v[size_t(side)] = float(v);
            e.w[size_t(side)] = float(w);
        }
        x = int(uint32_t(x) + uint32_t(dx));
        u += du;
        v += dv;
        w += dw;
    }
}

// A screen polygon's rows, from its top corner down: the right chain
// following the corners' order, the left going back; nothing where the
// left end isn't left of the right, so a quad seen from behind draws nothing.
void fillPolygon(const Polygon &p, const Target &t, const uint8_t *tile, std::vector<Edge> &edges) {
    std::array<int, kMaxCorners> rows{};
    for (int i = 0; i < p.count; ++i)
        rows[size_t(i)] = int(p.corners[size_t(i)].sy);
    int top = 0;
    int bottom = 0;
    for (int i = 1; i < p.count; ++i) {
        if (rows[size_t(i)] < rows[size_t(top)])
            top = i;
        if (rows[size_t(i)] > rows[size_t(bottom)])
            bottom = i;
    }
    for (int a = top, b = (top + 1) % p.count; a != bottom; a = b, b = (b + 1) % p.count)
        walkEdge(p, rows, a, b, 1, edges);
    for (int a = top, b = (top + p.count - 1) % p.count; a != bottom; a = b, b = (b + p.count - 1) % p.count)
        walkEdge(p, rows, a, b, 0, edges);
    for (int r = std::max(rows[size_t(top)], 0); r < std::min(rows[size_t(bottom)], t.height); ++r) {
        const Edge &e = edges[size_t(r)];
        const int width = e.x[1] - e.x[0];
        if (width <= 0 || e.x[0] < 0 || e.x[1] > t.width)
            continue;
        const double inv = 1.0 / width;
        const float dw = float((double(e.w[1]) - double(e.w[0])) * inv);
        const float du = float((double(e.u[1]) - double(e.u[0])) * inv);
        const float dv = float((double(e.v[1]) - double(e.v[0])) * inv);
        drawSpan(t.pixels + size_t(r) * t.pitch, e.x[0], width, e.w[0], e.u[0], e.v[0], dw, du, dv, tile);
    }
}

// The cube's 24 quads, as the software drawer draws them (0x4410b0, 0x4413d0).
void drawCube(const image::Image &strip, const Camera &cam, const Target &t) {
    std::array<Transformed, kPoints.size()> seen{};
    std::array<int, kPoints.size()> codes{};
    for (size_t i = 0; i < kPoints.size(); ++i) {
        seen[i] = transform(cam.toView, float(kPoints[i].x), float(kPoints[i].y), float(kPoints[i].z));
        codes[i] = clipCodes(seen[i]);
    }
    constexpr std::array<std::array<float, 2>, 4> kTexCorners{
        {{kTexNear, kTexNear}, {kTexFar, kTexNear}, {kTexFar, kTexFar}, {kTexNear, kTexFar}}};
    std::vector<Edge> edges(size_t(t.height));
    for (size_t q = 0; q < kQuadPoints.size(); ++q) {
        int all = kAll;
        int any = 0;
        for (const int i : kQuadPoints[q]) {
            all &= codes[size_t(i)];
            any |= codes[size_t(i)];
        }
        // Wholly beyond one side.
        if (any != kAll)
            continue;
        Polygon p;
        for (size_t k = 0; k < 4; ++k) {
            const Transformed &s = seen[size_t(kQuadPoints[q][k])];
            Corner c;
            c.x = s.x;
            c.y = s.y;
            c.z = s.z;
            c.u = kTexCorners[k][0];
            c.v = kTexCorners[k][1];
            c.codes = codes[size_t(kQuadPoints[q][k])];
            p.add(c);
        }
        if (all & kNear) {
            // As the game projects each point, once a frame (0x4417d0).
            for (int k = 0; k < p.count; ++k) {
                Corner &c = p.corners[size_t(k)];
                c.w = float(1.0 / double(c.z));
                c.sx = float((double(c.w) * c.x) * cam.halfWidth + cam.halfWidth);
                c.sy = float(double(cam.halfHeight) - (double(c.w) * c.y) * cam.halfHeight);
                c.u = float(double(c.w) * c.u);
                c.v = float(double(c.w) * c.v);
            }
        } else {
            clipNear(p);
            if (p.count < 3)
                continue;
            for (int k = 0; k < p.count; ++k)
                projectClipped(cam, p.corners[size_t(k)]);
        }
        const float h = cam.height;
        auto yCodes = [h](double y) { return (y >= 0.0 ? kTop : 0) | (y <= double(h) ? kBottom : 0); };
        if (!(all & kRight)) {
            clipSide(p, true, cam.width, kRight, true, [&](double y) { return kLeft | yCodes(y); });
            if (p.count < 3)
                continue;
        }
        if (!(all & kLeft)) {
            clipSide(p, true, 0.0f, kLeft, true, yCodes);
            if (p.count < 3)
                continue;
        }
        if (!(all & kBottom)) {
            clipSide(p, false, cam.height, kBottom, false, [](double) { return kTop; });
            if (p.count < 3)
                continue;
        }
        if (!(all & kTop)) {
            clipSide(p, false, 0.0f, kTop, false, [](double) { return 0; });
            if (p.count < 3)
                continue;
        }
        fillPolygon(p, t, strip.pixel(0, int(q) * kTile), edges);
    }
}

// The filter's halving of a picture drawn twice as big (0x44d6a0): each
// pixel the sum of four of the big one's round (2x + 1, 2y + 1), its
// corners where x + y is even and its sides' middles where it's odd, over
// 4, each channel's remainder carried to the next pixel of the row. The
// game's channels are 5-6-5's; in 24-bit colour Reluva sums 8-bit ones. A
// row's last pixel takes the next row's first, as the game's does. Under
// the last row the game reads past its picture: black, as the fresh pages
// Windows NT gives an allocation that big are past its end *(inferred)*.
void halve(const std::vector<uint8_t> &big, int width, int height, Surface &out, bool high) {
    const size_t bigWidth = size_t(width) * 2;
    static constexpr std::array<uint8_t, 4> kPast{};
    auto at = [&](int x, int y) {
        const size_t i = size_t(y) * bigWidth + size_t(x);
        return i < big.size() / 4 ? big.data() + i * 4 : kPast.data();
    };
    // Each channel's bits in 5-6-5.
    constexpr std::array<int, 3> kBits = {5, 6, 5};
    for (int y = 0; y < height; ++y) {
        uint8_t *row = out.row(y);
        std::array<int, 3> carry{};
        for (int x = 0; x < width; ++x) {
            const int bx = 2 * x;
            const int by = 2 * y;
            std::array<const uint8_t *, 4> taps{};
            if ((x + y) % 2 == 0)
                taps = {at(bx, by), at(bx + 2, by), at(bx, by + 2), at(bx + 2, by + 2)};
            else
                taps = {at(bx + 1, by), at(bx, by + 1), at(bx + 2, by + 1), at(bx + 1, by + 2)};
            for (size_t c = 0; c < 3; ++c) {
                const int shift = high ? 8 - kBits[c] : 0;
                int sum = carry[c];
                for (const uint8_t *t : taps)
                    sum += t[c] >> shift;
                carry[c] = sum & 3;
                const int v = sum >> 2;
                row[size_t(x) * 4 + c] = uint8_t(high ? (v << shift) | (v >> (kBits[c] - shift)) : v);
            }
            row[size_t(x) * 4 + 3] = 255;
        }
    }
}

} // namespace

void drawPanorama(const image::Image &strip, const ViewAngles &view, Surface &out, bool filter, ColourDepth colour) {
    if (strip.w != kPanoramaWidth || strip.h != kPanoramaHeight || out.w <= 0 || out.h <= 0)
        return;
    std::fill(out.pixels.begin(), out.pixels.end(), uint8_t(0));
    if (!filter) {
        drawCube(strip, makeCamera(view, out.w, out.h), Target{out.pixels.data(), out.w, out.h, size_t(out.pitch)});
        return;
    }
    // The camera's turn and scale are the window's; only the projection is twice the size (0x441186).
    Camera cam = makeCamera(view, out.w, out.h);
    cam.width *= 2;
    cam.height *= 2;
    cam.halfWidth = cam.width * 0.5f;
    cam.halfHeight = cam.height * 0.5f;
    std::vector<uint8_t> big(size_t(out.w) * out.h * 16, 0);
    drawCube(strip, cam, Target{big.data(), out.w * 2, out.h * 2, size_t(out.w) * 8});
    halve(big, out.w, out.h, out, colour == ColourDepth::kHigh);
}

void viewDirection(const ViewAngles &view, int width, int height, float x, float y, float &yaw, float &pitch) {
    // The screen's point at the camera's depth, turned back (0x44b320).
    const Camera cam = makeCamera(view, width, height);
    const float px = float(double(x) - cam.halfWidth);
    const float py = float(double(cam.halfHeight) - double(y));
    const Transformed t = transform(cam.fromView, px, py, cam.depth);
    const double length = std::sqrt(double(t.x) * t.x + double(t.y) * t.y + double(t.z) * t.z);
    const double inv = 1.0 / length;
    const float dx = float(inv * t.x);
    const float dy = float(inv * t.y);
    const float dz = float(inv * t.z);
    // π/2 less the angle from x, as the game turns its yaw; Reluva keeps it within 0 to 2π.
    double a = double(float(double(float(-maths::atan2(double(dy), double(dx)))) + double(kHalfPi)));
    if (a < 0)
        a += 2 * kPi;
    yaw = float(a);
    pitch = float(maths::acos(std::clamp(-double(dz), -1.0, 1.0)));
}

bool screenPoint(const ViewAngles &view, int width, int height, float yaw, float pitch, float &x, float &y) {
    // A point 1000 out that way, drawn only at 1 or more deep (0x44b3d0).
    const Camera cam = makeCamera(view, width, height);
    const double a = double(yaw) - double(kHalfPi);
    const double sp = maths::sin(double(pitch));
    const float px = float((maths::cos(a) * sp) * 1000.0);
    const float py = float((maths::sin(a) * sp) * -1000.0);
    const float pz = float(maths::cos(double(pitch)) * -1000.0);
    const Transformed t = transform(cam.toView, px, py, pz);
    if (t.z < 1.0f)
        return false;
    const double w = 1.0 / double(t.z);
    x = float((w * t.x + 1.0) * cam.halfWidth);
    y = float(double(cam.halfHeight) - (double(float(w)) * cam.halfHeight) * t.y);
    return true;
}

} // namespace reluva::phoenixvr
