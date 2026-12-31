// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Strata's own sprites, painted in code from simple lit shapes: every
// monster, item, effect and weapon a project gets without pictures of its
// own (docs/engines/strata/systems/content.md).

#include "engines/strata/content/sprites.h"

#include "common/fs.h"
#include "common/maths.h"
#include "engines/strata/content/paint.h"
#include "image/image.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <set>
#include <tuple>
#include <utility>

namespace reluva::strata {

namespace {

using paint::Pic;

std::string upper(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return out;
}

// A ball lit from the upper left; `range` shades between its dark and lit sides.
void ball(Pic &p, float cx, float cy, float rx, float ry, Ramp r, float base, float range = 4) {
    paint::ellipse(p, cx, cy, rx, ry, [&](float dx, float dy) {
        const float nz = std::sqrt(std::max(0.0f, 1 - dx * dx - dy * dy));
        const float light = -dx * 0.45f - dy * 0.6f + nz * 0.7f - 0.3f;
        return paint::shade(r, base + light * range, int(cx + dx * rx), int(cy + dy * ry));
    });
}

// A box shaded as if rounded across its width, lit from the left.
void slab(Pic &p, float x0, float y0, float x1, float y1, Ramp r, float base, float range = 3) {
    for (int y = int(y0); y < int(std::ceil(y1)); ++y)
        for (int x = int(x0); x < int(std::ceil(x1)); ++x) {
            const float u = ((float(x) + 0.5f - x0) / (x1 - x0)) * 2 - 1;
            const float v = (float(y) + 0.5f - y0) / (y1 - y0);
            const float light = -u * 0.5f + std::sqrt(std::max(0.0f, 1 - u * u)) * 0.6f - 0.25f - v * 0.3f;
            p.put(x, y, paint::shade(r, base + light * range, x, y));
        }
}

// A filled polygon, darker towards its bottom.
void poly(Pic &p, std::initializer_list<float> xy, Ramp r, float base, float range = 2) {
    const std::vector<float> pts(xy);
    float top = 1e9f;
    float bottom = -1e9f;
    for (size_t i = 1; i < pts.size(); i += 2) {
        top = std::min(top, pts[i]);
        bottom = std::max(bottom, pts[i]);
    }
    const float span = std::max(1.0f, bottom - top);
    paint::polygon(p, pts.data(), int(pts.size() / 2), [&](int x, int y) {
        return paint::shade(r, base + range * (0.5f - (float(y) - top) / span), x, y);
    });
}

void glowBall(Pic &p, float cx, float cy, float r, uint8_t core, uint8_t mid, uint8_t rim) {
    paint::ellipse(p, cx, cy, r, r, [&](float dx, float dy) {
        const float d = dx * dx + dy * dy;
        return d < 0.2f ? core : d < 0.55f ? mid : rim;
    });
}

// The outer fifth of an ellipse in colour `c`, leaving what's inside it as it is.
void ring(Pic &p, float cx, float cy, float rx, float ry, uint8_t c) {
    for (int y = int(cy - ry - 1); y <= int(cy + ry + 1); ++y)
        for (int x = int(cx - rx - 1); x <= int(cx + rx + 1); ++x) {
            const float dx = (float(x) + 0.5f - cx) / rx;
            const float dy = (float(y) + 0.5f - cy) / ry;
            const float d = dx * dx + dy * dy;
            if (d > 0.8f && d <= 1)
                p.put(x, y, c);
        }
}

// Darkens the pixels at the picture's edges, so a sprite reads against what's behind it.
void edge(Pic &p) {
    Pic out = p;
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const uint8_t c = p.px[size_t(y * p.w + x)];
            if (c == kTransparent || c >= kFullbright)
                continue;
            bool border = false;
            for (auto [dx, dy] : {std::pair{-1, 0}, {1, 0}, {0, -1}, {0, 1}}) {
                const int nx = x + dx;
                const int ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= p.w || ny >= p.h || p.px[size_t(ny * p.w + nx)] == kTransparent)
                    border = true;
            }
            if (border)
                out.px[size_t(y * p.w + x)] = rampIndex(Ramp(c / 16), std::max(1, c % 16 - 3));
        }
    p = std::move(out);
}

SpriteFrame toFrame(const Pic &p, int originX, int originY, bool fullbright = false) {
    SpriteFrame f;
    f.w = p.w;
    f.h = p.h;
    f.originX = originX;
    f.originY = originY;
    f.fullbright = fullbright;
    f.px.resize(size_t(p.w * p.h));
    for (int x = 0; x < p.w; ++x)
        for (int y = 0; y < p.h; ++y)
            f.px[size_t(x * p.h + y)] = p.px[size_t(y * p.w + x)];
    return f;
}

// A picture squashed to `fy` of its height and sheared `shear` pixels at the top: falling over.
Pic slump(const Pic &src, float fy, float shear) {
    Pic out(src.w, src.h);
    for (int y = 0; y < src.h; ++y) {
        const float from = float(src.h) - (float(src.h) - float(y)) / fy;
        if (from < 0)
            continue;
        const float lean = shear * (1 - float(y) / float(src.h));
        for (int x = 0; x < src.w; ++x) {
            const int sx = x - int(lean);
            if (sx >= 0 && sx < src.w)
                out.put(x, y, src.px[size_t(int(from) * src.w + sx)]);
        }
    }
    return out;
}

// The picture turned a quarter, lying on its side across a wider picture.
Pic lyingDown(const Pic &src, int w, int h) {
    Pic out(w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            // The figure's head to the left, its feet to the right, flattened.
            const int sy = x * src.h / w;
            const int sx = src.w / 2 + (y - h + 1) * src.w / (h * 2) + src.w / 4;
            if (sx >= 0 && sx < src.w && sy >= 0 && sy < src.h)
                out.put(x, y, src.px[size_t(sy * src.w + sx)]);
        }
    return out;
}

void bloodSplash(Pic &p, float cx, float cy, float r, uint32_t seed) {
    for (int i = 0; i < 14; ++i) {
        const float a = paint::hash(i, 1, seed) * 6.283f;
        const float d = paint::hash(i, 2, seed) * r;
        const float s = 1 + paint::hash(i, 3, seed) * 2;
        paint::ellipse(p, cx + maths::cos(a) * d, cy + maths::sin(a) * d * 0.6f, s, s,
                       [&](float, float) { return rampIndex(kRed, 5); });
    }
}

void bloodPool(Pic &p, float cx, float cy, float rx, float ry) {
    paint::ellipse(p, cx, cy, rx, ry, [&](float dx, float dy) {
        return paint::shade(kRed, 3.5f - dy * 1.5f + (dx < -0.3f && dy < 0 ? 1.5f : 0), int(cx + dx * rx),
                            int(cy + dy * ry));
    });
}

// A soldier: armour, helmet and visor of the given ramps, legs at a stride (0-3), arms and gun by pose.
struct Soldier {
    Ramp armor = kOlive;
    Ramp trim = kBrown;
    uint8_t visor = rampIndex(kYellow, 9);
    float bulk = 1; // wider for the enforcer
    bool shotgun = false;
    bool unarmed = false; // a character: no gun, hair of `hair` for a helmet, and eyes for a visor
    Ramp hair = kBrown;
};

enum class Pose { kStand, kStand2, kWalk, kAim, kFire, kPain };

Pic soldier(const Soldier &s, Pose pose, int stride, uint32_t seed) {
    Pic p(44, 60);
    const float cx = 22;
    const float bob = pose == Pose::kWalk && (stride % 2) ? -1.0f : 0.0f;
    const float lean = pose == Pose::kPain ? 3.0f : 0.0f;
    // Legs.
    const float swing = pose == Pose::kWalk ? maths::sin(float(stride) * kPi / 2) * 3 : 0;
    for (int side : {-1, 1}) {
        const float x = cx + float(side) * 5 + float(side) * swing * 0.5f;
        const float lift = pose == Pose::kWalk ? std::max(0.0f, float(side) * swing) : 0;
        slab(p, x - 3.5f, 34 + bob, x + 3.5f, 54 - lift + bob, s.armor, 5);
        slab(p, x - 4.5f, 53 - lift + bob, x + 4.5f, 60 - lift, kGray, 4); // boots
        slab(p, x - 3.5f, 40 + bob, x + 3.5f, 44 + bob, s.trim, 6, 2);     // knee pads
    }
    // Body.
    const float sw = 12 * s.bulk;
    const float ww = 8 * s.bulk;
    poly(p, {cx - sw + lean, 14 + bob, cx + sw + lean, 14 + bob, cx + ww, 35 + bob, cx - ww, 35 + bob}, s.armor, 7, 3);
    slab(p, cx - 7 * s.bulk + lean, 16 + bob, cx + 7 * s.bulk + lean, 26 + bob, s.trim, 7, 2); // chest plate
    slab(p, cx - ww, 32 + bob, cx + ww, 36 + bob, kBrown, 4, 1);                               // belt
    paint::rect(p, int(cx - 1), int(33 + bob), int(cx + 1), int(34 + bob), rampIndex(kYellow, 8));
    // Shoulders.
    ball(p, cx - sw + 2 + lean, 17 + bob, 5 * s.bulk, 4, s.armor, 8);
    ball(p, cx + sw - 2 + lean, 17 + bob, 5 * s.bulk, 4, s.armor, 7);
    // Arms and gun.
    const bool aiming = pose == Pose::kAim || pose == Pose::kFire;
    if (aiming) {
        slab(p, cx - sw + lean, 18 + bob, cx - sw + 6 + lean, 28 + bob, s.armor, 6);
        slab(p, cx + sw - 6 + lean, 18 + bob, cx + sw + lean, 28 + bob, s.armor, 5);
        // The gun held across the chest, its muzzle at the viewer.
        slab(p, cx - 9 + lean, 24 + bob, cx + 9 + lean, 29 + bob, kGray, 4, 2);
        ball(p, cx + lean, 26 + bob, s.shotgun ? 4.0f : 3.0f, s.shotgun ? 3.5f : 3.0f, kGray, 3, 2);
        paint::ellipse(p, cx + lean, 26 + bob, 1.5f, 1.5f, [](float, float) { return rampIndex(kGray, 1); });
        ball(p, cx - 9 + lean, 27 + bob, 3, 3, kFlesh, 8);
        ball(p, cx + 9 + lean, 27 + bob, 3, 3, kFlesh, 7);
        if (pose == Pose::kFire) {
            glowBall(p, cx + lean, 26 + bob, s.shotgun ? 9.0f : 7.0f, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        }
    } else {
        const float armSwing = pose == Pose::kWalk ? -swing : pose == Pose::kStand2 ? 0.7f : 0;
        slab(p, cx - sw - 1 + lean, 18 + bob + armSwing, cx - sw + 5 + lean, 34 + bob + armSwing, s.armor, 6);
        slab(p, cx + sw - 5 + lean, 18 + bob - armSwing, cx + sw + 1 + lean, 34 + bob - armSwing, s.armor, 5);
        ball(p, cx - sw + 2 + lean, 35 + bob + armSwing, 3, 3, kFlesh, 7);
        ball(p, cx + sw - 2 + lean, 35 + bob - armSwing, 3, 3, kFlesh, 6);
        // The gun hanging from the right hand, pointing down.
        if (!s.unarmed)
            slab(p, cx + sw - 3 + lean, 30 + bob - armSwing, cx + sw + 1 + lean, 46 + bob - armSwing, kGray, 3, 2);
    }
    // Head: helmet and visor, or hair and eyes.
    const float hx = cx + lean * 1.3f;
    ball(p, hx, 9 + bob, 7, 7.5f, kFlesh, 6, 3);
    if (s.unarmed) {
        ball(p, hx, 4 + bob, 7, 4, s.hair, 6, 2);
        for (int side : {-1, 1})
            paint::rect(p, int(hx) + side * 3 - (side < 0 ? 1 : 0), int(9 + bob),
                        int(hx) + side * 3 - (side < 0 ? 1 : 0), int(10 + bob), rampIndex(kGray, 1));
    } else {
        ball(p, hx, 7 + bob, 7.5f, 6, s.armor, 8, 3);
        paint::rect(p, int(hx - 5), int(9 + bob), int(hx + 5), int(11 + bob), s.visor);
        paint::rect(p, int(hx - 4), int(9 + bob), int(hx - 2), int(9 + bob), rampIndex(kGray, 14));
    }
    if (pose == Pose::kPain)
        bloodSplash(p, cx + lean, 22, 8, seed);
    edge(p);
    return p;
}

// How a thing turned `turn` eighths of a turn from the viewer (1 to 4: 4 its back) shows: `face`, how far its front
// points to the screen's left, 0 to 1; `wide`, how much of its width across the screen is left, 0 (its side) to 1.
struct Turn {
    float face;
    float wide;
    bool front; // its front's to be seen, at all
    bool back;  // its back is
};

Turn turned(int turn) {
    const float a = float(turn) * kPi / 4;
    return {maths::sin(a), std::fabs(maths::cos(a)), turn < 3, turn > 2};
}

// A soldier turned from the viewer, facing the screen's left (see Turn): the views soldier() has from the front.
Pic soldierTurned(const Soldier &s, Pose pose, int stride, uint32_t seed, int turn) {
    Pic p(44, 60);
    const Turn v = turned(turn);
    const float cx = 22;
    const float bob = pose == Pose::kWalk && (stride % 2) ? -1.0f : 0.0f;
    const float lean = pose == Pose::kPain ? (turn == 4 ? -3.0f : 3.0f) * v.wide - 3 * v.face : 0.0f;
    const float ahead = -v.face; // the screen's x of a step toward where it faces
    const bool aiming = pose == Pose::kAim || pose == Pose::kFire;
    // Seen from behind, the muzzle's flash shows past its sides; from in front it's over everything, so after.
    const float muzzleX = cx + lean + ahead * 17 * v.face;
    if (pose == Pose::kFire && v.back)
        glowBall(p, muzzleX, 24 + bob, s.shotgun ? 10.0f : 8.0f, glow::kWhite, glow::kPaleYellow, glow::kOrange);
    // Legs, the far one first, a stride swinging them along where it faces.
    const float swing = pose == Pose::kWalk ? maths::sin(float(stride) * kPi / 2) * 3 : 0;
    for (int side : {1, -1}) {
        const float x = cx + float(side) * 5 * v.wide + ahead * float(side) * swing * 1.4f * v.face;
        const float lift = pose == Pose::kWalk ? std::max(0.0f, float(side) * swing) * v.wide : 0;
        const float shade = side == 1 && v.wide < 0.8f ? 4.0f : 5.0f;
        slab(p, x - 3.5f, 34 + bob, x + 3.5f, 54 - lift + bob, s.armor, shade);
        // Boots, their toes toward where it faces.
        slab(p, x - 4.5f + std::min(0.0f, ahead) * 2.5f * v.face, 53 - lift + bob,
             x + 4.5f + std::max(0.0f, ahead) * 2.5f * v.face, 60 - lift, kGray, 4);
        if (v.front)
            slab(p, x - 3.5f + ahead * v.face, 40 + bob, x + 3.5f + ahead * v.face, 44 + bob, s.trim, 6, 2);
    }
    // The far arm, behind the body.
    const float sw = 12 * s.bulk * (0.5f + 0.5f * v.wide);
    const float ww = 8 * s.bulk * (0.6f + 0.4f * v.wide);
    const float armSwing = pose == Pose::kWalk ? -swing : pose == Pose::kStand2 ? 0.7f : 0;
    const auto arm = [&](float x, float swingBy, float shade) {
        if (aiming) {
            // Held out toward where it faces, to the gun.
            poly(p,
                 {x - 3, 18 + bob, x + 3, 18 + bob, x + 3 + ahead * 6 * v.face, 28 + bob, x - 3 + ahead * 6 * v.face,
                  28 + bob},
                 s.armor, shade);
            return;
        }
        const float along = ahead * swingBy * v.face;
        poly(p, {x - 3, 18 + bob, x + 3, 18 + bob, x + 3 + along, 34 + bob, x - 3 + along, 34 + bob}, s.armor, shade);
        ball(p, x + along, 35 + bob, 3, 3, kFlesh, shade + 1);
    };
    const float farX = cx + lean + sw - 2;
    const float nearX = cx + lean - (sw - 2) * (turn == 4 ? 1.0f : v.wide) + ahead * 2 * v.face;
    if (v.wide < 0.9f) {
        arm(farX - (1 - v.wide) * 4, armSwing, 4);
        // The gun hangs from the far hand, seen past the body.
        if (!aiming && !s.unarmed)
            slab(p, farX - 2 - (1 - v.wide) * 4 + ahead * armSwing * v.face, 30 + bob,
                 farX + 2 - (1 - v.wide) * 4 + ahead * armSwing * v.face, 46 + bob, kGray, 3, 2);
    }
    // Body, its chest plate toward where it faces, or a pack on its back.
    poly(p, {cx - sw + lean, 14 + bob, cx + sw + lean, 14 + bob, cx + ww, 35 + bob, cx - ww, 35 + bob}, s.armor, 7, 3);
    if (v.front) {
        const float px = cx + lean + ahead * 4 * v.face;
        const float half = 7 * s.bulk * (0.35f + 0.65f * v.wide);
        slab(p, px - half, 16 + bob, px + half, 26 + bob, s.trim, 7, 2);
    } else {
        const float px = cx + lean - ahead * 4 * v.face;
        const float half = 6 * s.bulk * (0.4f + 0.6f * v.wide);
        slab(p, px - half, 15 + bob, px + half, 29 + bob, s.trim, 5, 2);
        paint::rect(p, int(px - half + 1), int(18 + bob), int(px + half - 1), int(18 + bob), rampIndex(s.trim, 3));
    }
    slab(p, cx - ww, 32 + bob, cx + ww, 36 + bob, kBrown, 4, 1);
    if (v.front)
        paint::rect(p, int(cx + ahead * 4 * v.face - 1), int(33 + bob), int(cx + ahead * 4 * v.face + 1), int(34 + bob),
                    rampIndex(kYellow, 8));
    // Shoulders.
    ball(p, farX, 17 + bob, 5 * s.bulk * (0.6f + 0.4f * v.wide), 4, s.armor, 7);
    ball(p, nearX, 17 + bob, 5 * s.bulk * (0.6f + 0.4f * v.wide), 4, s.armor, 8);
    // The near arm, over the body; in its back's view both arms are near.
    if (v.wide >= 0.9f)
        arm(farX, -armSwing, 5);
    arm(nearX, armSwing, 6);
    if (aiming && !v.back) {
        // The gun held out toward where it faces.
        const float gx = cx + lean + ahead * 4 * v.face;
        const float gw = 4 + 9 * v.wide;
        const float gl = 14 * v.face;
        slab(p, std::min(gx - gw, gx - gw + ahead * gl), 24 + bob, std::max(gx + gw, gx + gw + ahead * gl), 29 + bob,
             kGray, 4, 2);
        ball(p, gx + ahead * 6 * v.face, 27 + bob, 3, 3, kFlesh, 8);
        if (pose == Pose::kFire)
            glowBall(p, muzzleX, 26 + bob, s.shotgun ? 9.0f : 7.0f, glow::kWhite, glow::kPaleYellow, glow::kOrange);
    } else if (aiming) {
        // From behind, the elbows out at its sides.
        for (int side : {-1, 1})
            ball(p, cx + lean + float(side) * (sw + 1), 24 + bob, 3, 3, s.armor, 5);
    }
    // Head: helmet, and the visor where it faces; from behind, the helmet's back.
    const float hx = cx + lean * 1.3f + ahead * 1.5f * v.face;
    ball(p, hx, 9 + bob, 7 * (0.8f + 0.2f * v.wide), 7.5f, kFlesh, 6, 3);
    if (s.unarmed) {
        // Hair over its back, and only the top of its head from in front; eyes toward where it faces.
        if (v.back)
            ball(p, hx, 7 + bob, 7 * (0.85f + 0.15f * v.wide), 6.5f, s.hair, 6, 2);
        else
            ball(p, hx - ahead * 2 * v.face, 4 + bob, 7 * (0.85f + 0.15f * v.wide), 4, s.hair, 6, 2);
        if (v.front) {
            const float ex = hx + ahead * 3 * v.face;
            const float gap = 3 * v.wide + 1;
            for (float x : {ex - gap, ex + gap})
                paint::rect(p, int(x), int(9 + bob), int(x), int(10 + bob), rampIndex(kGray, 1));
        }
    } else if (v.back) {
        ball(p, hx, 8 + bob, 7.5f * (0.85f + 0.15f * v.wide), 7.5f, s.armor, 7, 3);
    } else {
        ball(p, hx - ahead * v.face, 7 + bob, 7.5f * (0.85f + 0.15f * v.wide), 6, s.armor, 8, 3);
        const float vx = hx + ahead * 4 * v.face;
        const float half = 5 * v.wide + 1.5f;
        paint::rect(p, int(vx - half), int(9 + bob), int(vx + half), int(11 + bob), s.visor);
        paint::rect(p, int(vx - half + 1), int(9 + bob), int(vx - half + 2), int(9 + bob), rampIndex(kGray, 14));
    }
    if (pose == Pose::kPain)
        bloodSplash(p, cx + lean, 22, 8, seed);
    edge(p);
    return p;
}

void addDeaths(const std::function<void(const std::string &, const Pic &, int, int)> &put, const std::string &name,
               const Pic &stand, uint32_t seed) {
    Pic d1 = slump(stand, 0.95f, 5);
    bloodSplash(d1, float(d1.w) / 2, float(d1.h) * 0.35f, 10, seed);
    put(name + "_DIE1", d1, stand.w / 2, stand.h);
    Pic d2 = slump(stand, 0.7f, 9);
    bloodSplash(d2, float(d2.w) / 2 + 4, float(d2.h) * 0.5f, 12, seed + 1);
    put(name + "_DIE2", d2, stand.w / 2, stand.h);
    Pic d3 = slump(stand, 0.45f, 12);
    bloodSplash(d3, float(d3.w) / 2 + 6, float(d3.h) * 0.75f, 12, seed + 2);
    put(name + "_DIE3", d3, stand.w / 2, stand.h);
    const int lw = stand.h + 4;
    const int lh = std::max(10, stand.w / 2);
    Pic d4(lw, lh + 4);
    bloodPool(d4, float(lw) / 2, float(lh) + 1, float(lw) * 0.45f, 3);
    const Pic lying = lyingDown(stand, lw - 4, lh);
    for (int y = 0; y < lying.h; ++y)
        for (int x = 0; x < lying.w; ++x)
            if (const uint8_t c = lying.px[size_t(y * lying.w + x)]; c != kTransparent)
                d4.put(x + 2, y + 2, c);
    put(name + "_DIE4", d4, lw / 2, lh + 4);
    Pic dead(lw, lh + 4);
    bloodPool(dead, float(lw) / 2, float(lh) + 1, float(lw) * 0.5f, 3.5f);
    for (int y = 0; y < lying.h; ++y)
        for (int x = 0; x < lying.w; ++x)
            if (const uint8_t c = lying.px[size_t(y * lying.w + x)]; c != kTransparent && y > lying.h / 4)
                dead.put(x + 2, y + 3, c);
    bloodSplash(dead, float(lw) / 2, float(lh) * 0.7f, 8, seed + 3);
    put(name + "_DEAD", dead, lw / 2, lh + 4);
}

Pic crawler(int frame, bool bite, bool pain, uint32_t seed) {
    Pic p(56, 48);
    const float cx = 28;
    const float step = frame >= 0 ? maths::sin(float(frame) * kPi / 2) * 3 : 0;
    // Legs: four, splayed, with claws.
    for (int side : {-1, 1}) {
        const float lift = std::max(0.0f, float(side) * step);
        poly(p,
             {cx + float(side) * 10, 26, cx + float(side) * 22, 32 - lift, cx + float(side) * 24, 46 - lift,
              cx + float(side) * 17, 46 - lift, cx + float(side) * 15, 34},
             kPink, 5, 2);
        for (int c = 0; c < 3; ++c)
            paint::line(p, cx + float(side) * (17 + float(c) * 3), 45 - lift, cx + float(side) * (18 + float(c) * 3),
                        48 - lift, 1, rampIndex(kGray, 13));
    }
    // A hunched back, a big low head.
    ball(p, cx, 22, 20, 14, kPink, 7, 4);
    for (int i = 0; i < 5; ++i)
        ball(p, cx - 12 + float(i) * 6, 11 + float(std::abs(i - 2)), 2.5f, 3, kPurple, 7, 2); // spines
    const float jaw = bite ? 7.0f : 2.0f;
    ball(p, cx, 30, 13, 10, kPink, 8, 3);
    paint::ellipse(p, cx, 34 + jaw * 0.4f, 9, 2 + jaw * 0.6f,
                   [](float, float dy) { return dy < -0.3f ? rampIndex(kRed, 3) : rampIndex(kRed, 2); });
    for (int t = 0; t < 6; ++t) {
        const float tx = cx - 7.5f + float(t) * 3;
        paint::line(p, tx, 32 + jaw * 0.1f, tx + 0.5f, 34.5f + jaw * 0.2f, 1, rampIndex(kGray, 14));
        paint::line(p, tx + 1, 36 + jaw * 0.8f, tx + 1.5f, 34 + jaw * 0.6f, 1, rampIndex(kGray, 13));
    }
    for (int side : {-1, 1})
        glowBall(p, cx + float(side) * 6, 25, 2, glow::kPaleGreen, glow::kGreen, glow::kGreen);
    if (pain)
        bloodSplash(p, cx, 24, 10, seed);
    edge(p);
    return p;
}

Pic drone(int frame, int mode) {
    // mode: 0 flying, 1 charging, 2 firing, 3 hurt
    Pic p(44, 44);
    const float cx = 22;
    const float cy = 20 + (frame % 2 ? 1.0f : 0.0f);
    glowBall(p, cx, cy + 18, 6, glow::kPaleBlue, glow::kBlue, rampIndex(kBlue, 6)); // the hover jet
    for (int side : {-1, 1})
        poly(p,
             {cx + float(side) * 12, cy - 4, cx + float(side) * 21, cy - 9, cx + float(side) * 21, cy + 6,
              cx + float(side) * 12, cy + 5},
             kTeal, 6, 2);
    ball(p, cx, cy, 15, 15, kTeal, 8, 4);
    paint::rect(p, int(cx - 14), int(cy + 2), int(cx + 14), int(cy + 3), rampIndex(kTeal, 3));
    paint::line(p, cx + 4, cy - 14, cx + 7, cy - 21, 1, rampIndex(kGray, 9));
    glowBall(p, cx + 7, cy - 21, 1.5f, glow::kRed, glow::kRed, glow::kRed);
    ball(p, cx, cy - 1, 7, 7, kGray, 3, 2);
    const uint8_t eye = mode == 2 ? glow::kWhite : mode == 1 ? glow::kPaleYellow : glow::kRed;
    glowBall(p, cx, cy - 1, mode == 2 ? 6.0f : 4.5f, eye, mode >= 1 ? glow::kOrange : glow::kRed, glow::kDeepRed);
    if (mode == 1)
        ring(p, cx, cy - 1, 9, 9, glow::kOrange);
    if (mode == 3)
        for (int i = 0; i < 6; ++i)
            paint::line(p, cx, cy, cx + (paint::hash(i, 0, 9) - 0.5f) * 30, cy + (paint::hash(i, 1, 9) - 0.5f) * 30, 1,
                        glow::kPaleYellow);
    edge(p);
    return p;
}

// The crawler turned from the viewer, facing the screen's left (see Turn).
Pic crawlerTurned(int frame, bool bite, bool pain, uint32_t seed, int turn) {
    Pic p(56, 48);
    const Turn v = turned(turn);
    const float ahead = -v.face;
    const float cx = 28;
    const float step = frame >= 0 ? maths::sin(float(frame) * kPi / 2) * 3 : 0;
    // Legs: the far side's first, front and back pairs along where it faces.
    for (int side : {1, -1})
        for (int fb : {-1, 1}) {
            const float lift = std::max(0.0f, float(side * fb) * step);
            const float root = cx + float(side) * 10 * v.wide + ahead * float(fb) * 10 * v.face;
            const float foot = root + float(side) * 12 * v.wide + ahead * float(fb) * 4 * v.face;
            const float shade = side == 1 && v.wide < 0.8f ? 4.0f : 5.0f;
            poly(p, {root - 3, 26, root + 3, 26, foot + 3, 46 - lift, foot - 3, 46 - lift}, kPink, shade, 2);
            for (int c = 0; c < 3; ++c)
                paint::line(p, foot - 2 + float(c) * 2, 45 - lift, foot - 2 + float(c) * 2 + ahead * v.face, 48 - lift,
                            1, rampIndex(kGray, 13));
        }
    // The hunched back, longer seen from the side, its spines along it.
    const float bodyX = cx - ahead * 3 * v.face;
    ball(p, bodyX, 22, 20 * (0.75f + 0.25f * v.face), 14, kPink, 7, 4);
    for (int i = 0; i < 5; ++i)
        ball(p, bodyX + (float(i) - 2) * 6 * (0.5f + 0.5f * v.face), 11 + float(std::abs(i - 2)), 2.5f, 3, kPurple, 7,
             2);
    if (v.back) {
        // From behind: its rump, and a short tail.
        ball(p, bodyX, 28, 12 * (0.7f + 0.3f * v.wide), 8, kPink, 6, 3);
        poly(p, {bodyX - 2, 30, bodyX + 2, 30, bodyX - ahead * 6 * v.face + 1, 40, bodyX - ahead * 6 * v.face - 1, 40},
             kPurple, 5, 2);
    }
    if (turn < 4) {
        // The big low head, toward where it faces.
        const float hx = cx + ahead * 16 * v.face;
        const float jaw = bite ? 7.0f : 2.0f;
        ball(p, hx, 30, 13 * (0.65f + 0.35f * v.wide), 10, kPink, v.back ? 6.0f : 8.0f, 3);
        if (v.front) {
            const float mx = hx + ahead * 5 * v.face;
            const float half = 9 * (0.45f + 0.55f * v.wide);
            paint::ellipse(p, mx, 34 + jaw * 0.4f, half, 2 + jaw * 0.6f,
                           [](float, float dy) { return dy < -0.3f ? rampIndex(kRed, 3) : rampIndex(kRed, 2); });
            for (int tooth = 0; tooth < 4; ++tooth) {
                const float tx = mx - half + 1.5f + float(tooth) * (2 * half - 3) / 3;
                paint::line(p, tx, 32 + jaw * 0.1f, tx + 0.5f, 34.5f + jaw * 0.2f, 1, rampIndex(kGray, 14));
                paint::line(p, tx + 1, 36 + jaw * 0.8f, tx + 1.5f, 34 + jaw * 0.6f, 1, rampIndex(kGray, 13));
            }
            for (int side : {-1, 1})
                if (side == -1 || v.wide > 0.5f)
                    glowBall(p, hx + ahead * 3 * v.face + float(side) * 6 * v.wide, 25, 2, glow::kPaleGreen,
                             glow::kGreen, glow::kGreen);
        }
    }
    if (pain)
        bloodSplash(p, cx, 24, 10, seed);
    edge(p);
    return p;
}

// The drone turned from the viewer, facing the screen's left (see Turn): its eye goes round to its side, and its
// back is a panel of vents.
Pic droneTurned(int frame, int mode, int turn) {
    Pic p(44, 44);
    const Turn v = turned(turn);
    const float ahead = -v.face;
    const float cx = 22;
    const float cy = 20 + (frame % 2 ? 1.0f : 0.0f);
    glowBall(p, cx, cy + 18, 6, glow::kPaleBlue, glow::kBlue, rampIndex(kBlue, 6));
    // The fins, out at its sides: from the side, one sticks out behind it, toward the viewer.
    for (int side : {1, -1}) {
        const float root = cx + float(side) * 12 * v.wide - ahead * (1 - v.wide) * 6;
        const float tip = cx + float(side) * 21 * v.wide - ahead * (1 - v.wide) * 13;
        if (side == 1 && v.wide < 0.3f)
            continue;
        poly(p, {root, cy - 4, tip, cy - 9, tip, cy + 6, root, cy + 5}, kTeal, side == 1 ? 5.0f : 6.0f, 2);
    }
    // Charging or firing, seen from behind, its eye's glow shows round its edge.
    if (v.back && (mode == 1 || mode == 2)) {
        const uint8_t halo = mode == 2 ? glow::kPaleYellow : glow::kOrange;
        glowBall(p, cx + ahead * 4 * v.face, cy - 1, 18, halo, halo, halo);
    }
    ball(p, cx, cy, 15, 15, kTeal, 8, 4);
    paint::rect(p, int(cx - 14), int(cy + 2), int(cx + 14), int(cy + 3), rampIndex(kTeal, 3));
    const float ax = cx - ahead * 4 * v.face + 4 * v.wide * (v.back ? -1.0f : 1.0f);
    paint::line(p, ax, cy - 14, ax + 3 * v.wide - ahead * 2 * v.face, cy - 21, 1, rampIndex(kGray, 9));
    glowBall(p, ax + 3 * v.wide - ahead * 2 * v.face, cy - 21, 1.5f, glow::kRed, glow::kRed, glow::kRed);
    if (v.front) {
        const float ex = cx + ahead * 8 * v.face;
        const float sx = 0.4f + 0.6f * v.wide;
        paint::ellipse(p, ex, cy - 1, 7 * sx, 7, [](float, float) { return rampIndex(kGray, 3); });
        const uint8_t eye = mode == 2 ? glow::kWhite : mode == 1 ? glow::kPaleYellow : glow::kRed;
        const float r = mode == 2 ? 6.0f : 4.5f;
        paint::ellipse(p, ex, cy - 1, r * sx, r, [&](float dx, float dy) {
            const float d = dx * dx + dy * dy;
            return d < 0.3f ? eye : d < 0.7f ? (mode >= 1 ? glow::kOrange : glow::kRed) : glow::kDeepRed;
        });
        if (mode == 1)
            ring(p, ex, cy - 1, 9 * sx, 9, glow::kOrange);
    } else {
        // Vents on its back.
        const float bx = cx - ahead * 5 * v.face;
        for (int i = -1; i <= 1; ++i)
            paint::rect(p, int(bx - 5 * v.wide - 1), int(cy - 4 + float(i) * 4), int(bx + 5 * v.wide + 1),
                        int(cy - 3 + float(i) * 4), rampIndex(kTeal, 2));
    }
    if (mode == 3)
        for (int i = 0; i < 6; ++i)
            paint::line(p, cx, cy, cx + (paint::hash(i, 0, 9) - 0.5f) * 30, cy + (paint::hash(i, 1, 9) - 0.5f) * 30, 1,
                        glow::kPaleYellow);
    edge(p);
    return p;
}

Pic droneWreck(int stage) {
    Pic p(48, 40);
    if (stage < 2) {
        Pic d = drone(0, 0);
        for (int y = 0; y < d.h; ++y)
            for (int x = 0; x < d.w; ++x)
                if (const uint8_t c = d.px[size_t(y * d.w + x)];
                    c != kTransparent && paint::hash(x, y, uint32_t(7 + stage)) > 0.15f * float(stage + 1))
                    p.put(x + 2, y - 4 + stage * 6, c >= kFullbright ? rampIndex(kGray, 4) : c);
        glowBall(p, 24, 20, 10 + float(stage) * 5, glow::kPaleYellow, glow::kOrange, glow::kRedOrange);
    } else if (stage == 2) {
        glowBall(p, 24, 22, 16, glow::kOrange, glow::kRedOrange, glow::kDeepRed);
        for (int i = 0; i < 8; ++i)
            ball(p, 24 + (paint::hash(i, 0, 3) - 0.5f) * 36, 24 + (paint::hash(i, 1, 3) - 0.5f) * 20, 3, 3, kTeal, 6);
    } else {
        // The wreck on the floor.
        ball(p, 24, 34, 14, 6, kTeal, 5, 3);
        ball(p, 14, 36, 5, 3, kTeal, 6, 2);
        ball(p, 35, 37, 6, 3, kGray, 4, 2);
        paint::rect(p, 20, 31, 27, 33, rampIndex(kGray, 2));
        edge(p);
    }
    return p;
}

Soldier bruteLook() {
    Soldier b;
    b.armor = kRust;
    b.trim = kGray;
    b.visor = glow::kRed;
    b.bulk = 1.25f;
    return b;
}

Pic brute(Pose pose, int stride, uint32_t seed) {
    // A soldier's shape, half again as big, with a rocket pod on each shoulder.
    const Pic small = soldier(bruteLook(), pose, stride, seed);
    Pic p(68, 92);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const int sx = x * small.w / p.w;
            const int sy = y * small.h / p.h;
            if (const uint8_t c = small.px[size_t(sy * small.w + sx)]; c != kTransparent)
                p.put(x, y, c);
        }
    for (int side : {-1, 1}) {
        const float x = 34 + float(side) * 22;
        slab(p, x - 8, 14, x + 8, 30, kGray, 6, 3);
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c)
                paint::ellipse(p, x - 3.5f + float(c) * 7, 18.5f + float(r) * 7, 2.2f, 2.2f, [&](float, float) {
                    return pose == Pose::kFire && r == 0 ? glow::kOrange : rampIndex(kGray, 1);
                });
    }
    if (pose == Pose::kFire)
        for (int side : {-1, 1})
            glowBall(p, 34 + float(side) * 22, 14, 7, glow::kWhite, glow::kPaleYellow, glow::kOrange);
    edge(p);
    return p;
}

Pic bruteTurned(Pose pose, int stride, uint32_t seed, int turn) {
    const Pic small = soldierTurned(bruteLook(), pose, stride, seed, turn);
    const Turn v = turned(turn);
    const float ahead = -v.face;
    Pic p(68, 92);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const int sx = x * small.w / p.w;
            const int sy = y * small.h / p.h;
            if (const uint8_t c = small.px[size_t(sy * small.w + sx)]; c != kTransparent)
                p.put(x, y, c);
        }
    // The rocket pods, the far one first; their tubes open toward where it faces.
    for (int side : {1, -1}) {
        const float x = 34 + float(side) * 22 * (0.3f + 0.7f * v.wide) + ahead * 2 * v.face;
        const float half = 8 * (0.55f + 0.45f * v.wide);
        slab(p, x - half - 2 * v.face, 14, x + half + 2 * v.face, 30, kGray, side == 1 && v.wide < 0.8f ? 5.0f : 6.0f,
             3);
        if (v.front)
            for (int r = 0; r < 2; ++r)
                for (int c = 0; c < 2; ++c) {
                    const float tx = x + ahead * (half + 1) * v.face + (float(c) - 0.5f) * 7 * v.wide;
                    paint::ellipse(p, tx, 18.5f + float(r) * 7, 2.2f * (0.4f + 0.6f * v.wide), 2.2f, [&](float, float) {
                        return pose == Pose::kFire && r == 0 ? glow::kOrange : rampIndex(kGray, 1);
                    });
                }
        if (pose == Pose::kFire && v.front)
            glowBall(p, x + ahead * (half + 4) * v.face, 14, 7, glow::kWhite, glow::kPaleYellow, glow::kOrange);
    }
    if (pose == Pose::kFire && v.back)
        for (int side : {-1, 1})
            glowBall(p, 34 + float(side) * 22 * v.wide, 8, 6, glow::kWhite, glow::kPaleYellow, glow::kOrange);
    edge(p);
    return p;
}

// An explosion: a ball of fire growing, then smoke.
Pic boom(int stage) {
    Pic p(64, 64);
    const float r = 14 + float(stage) * 8;
    for (int i = 0; i < 9; ++i) {
        const float a = float(i) * 0.7f;
        const float d = r * 0.45f * paint::hash(i, stage, 11);
        const float cx = 32 + maths::cos(a) * d;
        const float cy = 32 + maths::sin(a) * d;
        const float rr = r * (0.4f + paint::hash(i, stage, 12) * 0.35f);
        if (stage < 2)
            glowBall(p, cx, cy, rr, stage == 0 ? glow::kWhite : glow::kPaleYellow, glow::kOrange, glow::kRedOrange);
        else
            ball(p, cx, cy, rr, rr, kGray, 6, 3);
    }
    if (stage == 2)
        glowBall(p, 32, 34, 8, glow::kOrange, glow::kRedOrange, glow::kDeepRed);
    return p;
}

Pic smallFlash(int stage, uint8_t core, uint8_t mid, uint8_t rim) {
    Pic p(24, 24);
    const float r = 4 + float(stage) * 3;
    glowBall(p, 12, 12, r, stage < 2 ? core : mid, mid, rim);
    for (int i = 0; i < 4 + stage * 2; ++i) {
        const float a = paint::hash(i, stage, 5) * 6.283f;
        p.put(int(12 + maths::cos(a) * (r + 2)), int(12 + maths::sin(a) * (r + 2)), rim);
    }
    return p;
}

// The pickups: each a little picture standing on the floor.
Pic vial(bool shine) {
    Pic p(10, 14);
    slab(p, 2, 4, 8, 14, kBlue, 9, 3);
    paint::rect(p, 3, 1, 6, 3, rampIndex(kGray, 12));
    if (shine)
        paint::rect(p, 3, 6, 3, 11, glow::kPaleBlue);
    edge(p);
    return p;
}

Pic medBox(int w, int h) {
    Pic p(w, h);
    slab(p, 0, float(h) * 0.25f, float(w), float(h), kGray, 13, 2);
    poly(p, {1, float(h) * 0.25f, float(w) - 1, float(h) * 0.25f, float(w) - 3, 1, 3, 1}, kGray, 14, 1);
    const int cx = w / 2;
    const int cy = h * 5 / 8;
    const int arm = std::max(2, w / 6);
    paint::rect(p, cx - arm / 2, cy - arm - 1, cx + arm / 2, cy + arm + 1, rampIndex(kGreen, 8));
    paint::rect(p, cx - arm - 1, cy - arm / 2, cx + arm + 1, cy + arm / 2, rampIndex(kGreen, 8));
    edge(p);
    return p;
}

Pic armorVest(Ramp r, bool shine) {
    Pic p(30, 22);
    poly(p, {2, 2, 10, 0, 15, 5, 20, 0, 28, 2, 26, 21, 4, 21}, r, 8, 3);
    slab(p, 9, 6, 21, 18, r, 9, 3);
    paint::rect(p, 14, 6, 15, 20, rampIndex(r, 4));
    if (shine)
        paint::line(p, 6, 4, 11, 16, 1, rampIndex(r, 13));
    edge(p);
    return p;
}

Pic shard(bool bright) {
    Pic p(12, 16);
    poly(p, {6, 0, 11, 8, 6, 16, 1, 8}, kGreen, bright ? 12.0f : 9.0f, 4);
    paint::line(p, 6, 2, 6, 14, 1, bright ? glow::kPaleGreen : rampIndex(kGreen, 13));
    return p;
}

Pic ammoClip() {
    Pic p(8, 14);
    slab(p, 1, 2, 7, 14, kGray, 5, 2);
    paint::rect(p, 2, 0, 5, 2, rampIndex(kYellow, 9));
    edge(p);
    return p;
}

Pic boxOf(int w, int h, Ramp r, Ramp label) {
    Pic p(w, h);
    slab(p, 0, float(h) * 0.3f, float(w), float(h), r, 6, 2);
    poly(p, {0, float(h) * 0.3f, float(w), float(h) * 0.3f, float(w) - 4, 0, 4, 0}, r, 9, 1);
    paint::rect(p, w / 4, h / 2, w * 3 / 4, h * 3 / 4, rampIndex(label, 9));
    edge(p);
    return p;
}

Pic shells(int count) {
    Pic p(4 + count * 5, 12);
    for (int i = 0; i < count; ++i) {
        slab(p, float(2 + i * 5), 2, float(6 + i * 5), 10, kRed, 7, 3);
        paint::rect(p, 2 + i * 5, 9, 5 + i * 5, 11, rampIndex(kYellow, 9));
    }
    edge(p);
    return p;
}

Pic cell(int w, int h) {
    Pic p(w, h);
    slab(p, 0, 2, float(w), float(h), kGray, 7, 3);
    paint::rect(p, 2, 4, w - 3, h - 3, glow::kCyan);
    paint::rect(p, 3, 5, w - 4, h / 2, glow::kPaleBlue);
    paint::rect(p, w / 2 - 2, 0, w / 2 + 1, 2, rampIndex(kGray, 10));
    return p;
}

Pic rocketAmmo(bool flame) {
    Pic p(10, 30);
    slab(p, 2, 6, 8, 26, kGray, 10, 3);
    poly(p, {2, 6, 8, 6, 5, 0}, kRed, 8, 2);
    poly(p, {0, 26, 10, 26, 8, 20, 2, 20}, kGray, 5, 2);
    if (flame)
        glowBall(p, 5, 28, 2, glow::kPaleYellow, glow::kOrange, glow::kOrange);
    edge(p);
    return p;
}

// A gun lying side on: body, barrel, grip.
Pic gunPickup(int length, Ramp r, int barrel, bool drum) {
    Pic p(length + 4, 16);
    slab(p, 2, 4, float(length - barrel), 10, r, 7, 2);
    slab(p, float(length - barrel), 5, float(length + 2), 8, kGray, 5, 2);
    poly(p, {6, 10, 11, 10, 9, 16, 4, 16}, kBrown, 5, 2);
    if (drum)
        ball(p, float(length) * 0.45f, 11, 4, 4, kGray, 5, 2);
    edge(p);
    return p;
}

Pic keycard(Ramp r, bool shine) {
    Pic p(14, 12);
    slab(p, 0, 2, 14, 12, kGray, 12, 2);
    paint::rect(p, 1, 4, 12, 7, rampIndex(r, 9));
    if (shine)
        paint::rect(p, 9, 8, 12, 10, r == kRed ? glow::kRed : r == kBlue ? glow::kBlue : glow::kYellow);
    edge(p);
    return p;
}

Pic barrel(bool bubble) {
    Pic p(26, 40);
    slab(p, 1, 4, 25, 40, kGreen, 7, 4);
    paint::ellipse(p, 13, 4, 12, 4, [](float dx, float) { return paint::shade(kGreen, 9 - dx * 2, 0, 0); });
    paint::ellipse(p, 13, 4, 9, 2.5f, [](float, float) { return glow::kPaleGreen; });
    for (int band : {12, 30})
        slab(p, 1, float(band), 25, float(band + 3), kGray, 6, 3);
    for (int x = 2; x < 24; x += 4)
        paint::line(p, float(x), 20, float(x + 3), 24, 2, rampIndex(kYellow, 9));
    if (bubble)
        glowBall(p, 16, 4, 2, glow::kWhite, glow::kPaleGreen, glow::kGreen);
    edge(p);
    return p;
}

Pic personMarker(uint8_t color, bool arrow) {
    Pic p(32, 56);
    ball(p, 16, 8, 6, 7, kGray, 9);
    slab(p, 8, 15, 24, 38, kGray, 8, 2);
    slab(p, 9, 38, 15, 56, kGray, 6, 2);
    slab(p, 17, 38, 23, 56, kGray, 6, 2);
    if (arrow)
        poly(p, {10, 22, 22, 22, 22, 18, 30, 26, 22, 34, 22, 30, 10, 30}, Ramp(color / 16), float(color % 16), 0);
    else
        paint::ellipse(p, 16, 26, 7, 7, [&](float, float) { return color; });
    edge(p);
    return p;
}

Pic fire(int frame) {
    Pic p(20, 28);
    for (int i = 0; i < 7; ++i) {
        const float x = 10 + (paint::hash(i, frame, 21) - 0.5f) * 8;
        const float y = 18 - float(i) * 2.2f + paint::hash(i, frame, 22) * 3;
        const float r = 6 - float(i) * 0.7f;
        glowBall(p, x, y, r, glow::kPaleYellow, glow::kOrange, glow::kRedOrange);
    }
    return p;
}

// The weapons the player holds, seen from behind: drawn over the view, bottom middle.
Pic handGun(int kind, int frame) {
    // kind: 0 fist, 1 pistol, 2 scattergun, 3 autorifle, 4 plasma gun, 5 launcher
    Pic p(120, 110);
    const float cx = 60;
    auto hand = [&](float x, float y, float s) {
        ball(p, x, y, 11 * s, 9 * s, kFlesh, 8, 3);
        for (int f = 0; f < 4; ++f)
            ball(p, x - 7 * s + float(f) * 4.6f * s, y - 7 * s, 3 * s, 3.5f * s, kFlesh, 9, 2);
        slab(p, x - 10 * s, y + 6 * s, x + 10 * s, 110, kOlive, 6, 3); // sleeve
    };
    const bool firing = frame == 1;
    switch (kind) {
    case 0: {
        const float reach = firing ? -30.0f : 0.0f;
        const float scale = firing ? 1.2f : 1.0f;
        ball(p, cx + 22 + reach * 0.5f, 82 + reach, 15 * scale, 13 * scale, kFlesh, 8, 3);
        for (int f = 0; f < 4; ++f)
            ball(p, cx + 12 + reach * 0.5f + float(f) * 6.5f * scale, 72 + reach, 4 * scale, 4.5f * scale, kFlesh, 9,
                 2);
        slab(p, cx + 8 + reach * 0.5f, 92 + reach, cx + 36 + reach * 0.5f, 110, kOlive, 6, 3);
        break;
    }
    case 1:
        if (firing)
            glowBall(p, cx, 36, 12, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        poly(p, {cx - 7, 46, cx + 7, 46, cx + 10, 80, cx - 10, 80}, kGray, 6, 3);
        slab(p, cx - 4, 44, cx + 4, 50, kGray, 3, 1);
        paint::rect(p, int(cx - 1), 44, int(cx + 1), 46, rampIndex(kGray, 1));
        hand(cx, 88, 1);
        break;
    case 2:
        if (firing)
            glowBall(p, cx, 30, 18, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        poly(p, {cx - 9, 38, cx + 9, 38, cx + 16, 90, cx - 16, 90}, kGray, 5, 3);
        poly(p, {cx - 8, 60, cx + 8, 60, cx + 14, 92, cx - 14, 92}, kBrown, 7, 3);
        ball(p, cx - 4, 39, 4, 3, kGray, 2, 1);
        ball(p, cx + 4, 39, 4, 3, kGray, 2, 1);
        hand(cx - 2, frame == 2 ? 84 : 94, 1.1f);
        break;
    case 3:
        if (firing)
            glowBall(p, cx, 34, 11, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        poly(p, {cx - 5, 42, cx + 5, 42, cx + 13, 92, cx - 13, 92}, kGray, 4, 3);
        slab(p, cx - 12, 62, cx + 12, 70, kNavy, 6, 2);
        slab(p, cx + 10, 66, cx + 22, 86, kGray, 3, 2); // the magazine
        ball(p, cx, 43, 3, 2.5f, kGray, 1, 1);
        hand(cx, 96, 1);
        break;
    case 4:
        poly(p, {cx - 12, 40, cx + 12, 40, cx + 20, 92, cx - 20, 92}, kTeal, 7, 3);
        slab(p, cx - 9, 52, cx + 9, 72, kGray, 4, 2);
        paint::rect(p, int(cx - 6), 56, int(cx + 6), 66, firing ? glow::kPaleBlue : glow::kCyan);
        glowBall(p, cx, 41, firing ? 9.0f : 5.0f, firing ? glow::kWhite : glow::kPaleBlue, glow::kCyan, glow::kBlue);
        hand(cx, 98, 1.1f);
        break;
    case 5:
        if (firing)
            glowBall(p, cx, 34, 20, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        slab(p, cx - 15, 36, cx + 15, 92, kOlive, 6, 4);
        paint::ellipse(p, cx, 37, 13, 5, [](float, float) { return rampIndex(kGray, 1); });
        slab(p, cx - 18, 70, cx + 18, 78, kGray, 5, 2);
        hand(cx + 4, 100, 1.1f);
        break;
    default:
        break;
    }
    edge(p);
    return p;
}

Pic terminal(bool alt) {
    Pic p(32, 48);
    poly(p, {4, 48, 28, 48, 24, 20, 8, 20}, kGray, 6, 3);
    slab(p, 2, 4, 30, 24, kGray, 8, 3);
    paint::rect(p, 5, 7, 26, 20, rampIndex(kGray, 1));
    for (int row = 0; row < 4; ++row) {
        const int len = 6 + int(paint::hash(row, alt ? 1 : 0, 31) * 14);
        paint::rect(p, 7, 9 + row * 3, 7 + len, 9 + row * 3, row == 0 && alt ? glow::kPaleGreen : glow::kGreen);
    }
    paint::rect(p, 8, 30, 23, 33, rampIndex(kGray, 4));
    return p;
}

// A station: a cabinet with a lit panel of `lit` showing its sign; dark when empty, and `alt` the panel's second blink.
Pic station(uint8_t lit, bool cross, bool alt, bool empty) {
    Pic p(30, 56);
    slab(p, 2, 4, 28, 56, kGray, 7, 3);
    poly(p, {2, 4, 28, 4, 25, 0, 5, 0}, kGray, 10, 1);
    const uint8_t panel = empty ? rampIndex(kGray, 2) : alt ? glow::kWhite : lit;
    paint::rect(p, 6, 8, 23, 25, rampIndex(kGray, 1));
    if (cross) {
        paint::rect(p, 12, 10, 17, 23, panel);
        paint::rect(p, 8, 14, 21, 19, panel);
    } else {
        for (int row = 0; row < 3; ++row)
            paint::rect(p, 9, 11 + row * 5, 20, 13 + row * 5, panel);
    }
    // Its charge's bar, and the slot it gives from.
    paint::rect(p, 6, 30, 23, 32, empty ? rampIndex(kGray, 2) : glow::kGreen);
    paint::rect(p, 9, 40, 20, 46, rampIndex(kGray, 2));
    edge(p);
    return p;
}

} // namespace

SpriteSet::SpriteSet(const Palette &palette) : _palette(palette) {
    auto put = [&](const std::string &name, const Pic &p, int originX, int originY, bool bright = false) {
        add(name, toFrame(p, originX, originY, bright));
    };
    auto standing = [&](const std::string &name, const Pic &p, bool bright = false) {
        const int w = p.w;
        const int h = p.h;
        put(name, p, w / 2, h, bright);
    };
    // Projectiles and effects hang at their middle: a projectile's place is its middle's height less 4.
    auto floating = [&](const std::string &name, const Pic &p, bool bright = true) {
        const int w = p.w;
        const int h = p.h;
        put(name, p, w / 2, h / 2 + 4, bright);
    };

    // Soldiers.
    Soldier grunt;
    Soldier enforcer;
    enforcer.armor = kNavy;
    enforcer.trim = kGray;
    enforcer.visor = glow::kRedOrange;
    enforcer.bulk = 1.15f;
    enforcer.shotgun = true;
    for (auto [name, look, seed] :
         {std::tuple{std::string("GRUNT"), grunt, 1u}, std::tuple{std::string("ENFORCER"), enforcer, 2u}}) {
        // Each living frame from the front, and turned: name@2 to name@5 (sprites.h's views).
        const auto posed = [&](const std::string &frame, Pose pose, int stride) {
            standing(frame, soldier(look, pose, stride, seed));
            for (int turn = 1; turn <= 4; ++turn)
                standing(viewName(frame, turn + 1), soldierTurned(look, pose, stride, seed, turn));
        };
        posed(name + "_STAND", Pose::kStand, 0);
        posed(name + "_STAND2", Pose::kStand2, 0);
        for (int s = 0; s < 4; ++s)
            posed(name + "_WALK" + std::to_string(s + 1), Pose::kWalk, s);
        posed(name + "_AIM", Pose::kAim, 0);
        posed(name + "_FIRE", Pose::kFire, 0);
        posed(name + "_PAIN", Pose::kPain, 0);
        addDeaths([&](const std::string &n, const Pic &p, int ox, int oy) { put(n, p, ox, oy); }, name,
                  soldier(look, Pose::kStand, 0, seed), seed);
    }

    // The players as the others see them, one colour each: PLAYER for the first, PLAYER2 to PLAYER4 for the rest
    // (playerFrame()).
    const std::array<Ramp, kPlayerColours> colours{kGreen, kRed, kBlue, kYellow};
    for (int c = 0; c < kPlayerColours; ++c) {
        Soldier look;
        look.armor = colours[size_t(c)];
        look.trim = kGray;
        look.visor = rampIndex(kTeal, 12);
        const std::string name = c == 0 ? "PLAYER" : "PLAYER" + std::to_string(c + 1);
        const uint32_t seed = 21u + uint32_t(c);
        const auto posed = [&](const std::string &frame, Pose pose, int stride) {
            standing(frame, soldier(look, pose, stride, seed));
            for (int turn = 1; turn <= 4; ++turn)
                standing(viewName(frame, turn + 1), soldierTurned(look, pose, stride, seed, turn));
        };
        posed(name + "_STAND", Pose::kStand, 0);
        for (int s = 0; s < 4; ++s)
            posed(name + "_WALK" + std::to_string(s + 1), Pose::kWalk, s);
        posed(name + "_FIRE", Pose::kFire, 0);
        posed(name + "_PAIN", Pose::kPain, 0);
        addDeaths([&](const std::string &n, const Pic &p, int ox, int oy) { put(n, p, ox, oy); }, name,
                  soldier(look, Pose::kStand, 0, seed), seed);
    }

    // The people to talk to: unarmed, so with only the poses they have, from all round.
    Soldier tech;
    tech.armor = kTeal;
    tech.trim = kGray;
    tech.unarmed = true;
    tech.hair = kBrown;
    Soldier worker;
    worker.armor = kOrange;
    worker.trim = kTan;
    worker.unarmed = true;
    worker.hair = kGray;
    worker.bulk = 1.08f;
    for (auto [name, look, seed] :
         {std::tuple{std::string("TECH"), tech, 11u}, std::tuple{std::string("WORKER"), worker, 12u}}) {
        const auto posed = [&](const std::string &frame, Pose pose) {
            standing(frame, soldier(look, pose, 0, seed));
            for (int turn = 1; turn <= 4; ++turn)
                standing(viewName(frame, turn + 1), soldierTurned(look, pose, 0, seed, turn));
        };
        posed(name + "_STAND", Pose::kStand);
        posed(name + "_STAND2", Pose::kStand2);
        posed(name + "_PAIN", Pose::kPain);
        addDeaths([&](const std::string &n, const Pic &p, int ox, int oy) { put(n, p, ox, oy); }, name,
                  soldier(look, Pose::kStand, 0, seed), seed);
    }

    // The brute.
    const auto brutePosed = [&](const std::string &frame, Pose pose, int stride) {
        standing(frame, brute(pose, stride, 3));
        for (int turn = 1; turn <= 4; ++turn)
            standing(viewName(frame, turn + 1), bruteTurned(pose, stride, 3, turn));
    };
    brutePosed("BRUTE_STAND", Pose::kStand, 0);
    brutePosed("BRUTE_STAND2", Pose::kStand2, 0);
    for (int s = 0; s < 4; ++s)
        brutePosed("BRUTE_WALK" + std::to_string(s + 1), Pose::kWalk, s);
    brutePosed("BRUTE_AIM", Pose::kAim, 0);
    brutePosed("BRUTE_FIRE", Pose::kFire, 0);
    brutePosed("BRUTE_PAIN", Pose::kPain, 0);
    addDeaths([&](const std::string &n, const Pic &p, int ox, int oy) { put(n, p, ox, oy); }, "BRUTE",
              brute(Pose::kStand, 0, 3), 4);

    // The crawler.
    const auto crawlerPosed = [&](const std::string &frame, int step, bool bite, bool pain) {
        standing(frame, crawler(step, bite, pain, 5));
        for (int turn = 1; turn <= 4; ++turn)
            standing(viewName(frame, turn + 1), crawlerTurned(step, bite, pain, 5, turn));
    };
    crawlerPosed("CRAWLER_STAND", 0, false, false);
    crawlerPosed("CRAWLER_STAND2", -1, false, false);
    for (int s = 0; s < 4; ++s)
        crawlerPosed("CRAWLER_WALK" + std::to_string(s + 1), s, false, false);
    crawlerPosed("CRAWLER_BITE1", 0, true, false);
    crawlerPosed("CRAWLER_BITE2", 2, true, false);
    crawlerPosed("CRAWLER_PAIN", 0, false, true);
    {
        const Pic body = crawler(0, false, false, 6);
        Pic d1 = slump(body, 0.85f, 4);
        bloodSplash(d1, 28, 22, 12, 7);
        standing("CRAWLER_DIE1", d1);
        Pic d2 = slump(body, 0.6f, 6);
        bloodSplash(d2, 28, 30, 14, 8);
        standing("CRAWLER_DIE2", d2);
        Pic d3 = slump(body, 0.35f, 2);
        bloodPool(d3, 28, 44, 24, 4);
        standing("CRAWLER_DIE3", d3);
        Pic dead(60, 20);
        bloodPool(dead, 30, 15, 28, 5);
        const Pic flat = slump(body, 0.3f, 0);
        for (int y = 30; y < 48; ++y)
            for (int x = 0; x < 56; ++x)
                if (const uint8_t c = flat.px[size_t(y * 56 + x)]; c != kTransparent)
                    dead.put(x + 2, y - 30, c);
        standing("CRAWLER_DEAD", dead);
    }

    // The drone: it hovers, its middle at its place's height plus 20.
    auto hovering = [&](const std::string &name, const Pic &p) {
        const int w = p.w;
        put(name, p, w / 2, 42, false);
    };
    const auto dronePosed = [&](const std::string &frame, int step, int mode) {
        hovering(frame, drone(step, mode));
        for (int turn = 1; turn <= 4; ++turn)
            hovering(viewName(frame, turn + 1), droneTurned(step, mode, turn));
    };
    dronePosed("DRONE1", 0, 0);
    dronePosed("DRONE2", 1, 0);
    dronePosed("DRONE_CHARGE", 0, 1);
    dronePosed("DRONE_FIRE", 0, 2);
    dronePosed("DRONE_PAIN", 0, 3);
    hovering("DRONE_DIE1", droneWreck(0));
    hovering("DRONE_DIE2", droneWreck(1));
    standing("DRONE_DIE3", droneWreck(2), true);
    standing("DRONE_DEAD", droneWreck(3));

    // The turret: a gun head on a post, its eye red, flashing as it fires; a wreck of the same when killed. The
    // ceiling's is the head on a short arm, upside down.
    const auto turretHead = [](Pic &p, int top, bool firing, bool eyeOn) {
        slab(p, 4, float(top), 28, float(top) + 14, kGray, 8, 3);
        slab(p, 12, float(top) + 4, 30, float(top) + 9, kGray, 5, 2);
        glowBall(p, 10, float(top) + 7, 2.5f, eyeOn ? glow::kWhite : glow::kRed, glow::kRed, glow::kDeepRed);
        if (firing)
            glowBall(p, 30, float(top) + 6, 4, glow::kWhite, glow::kPaleYellow, glow::kOrange);
    };
    const auto flipped = [](const Pic &in) {
        Pic out(in.w, in.h);
        for (int y = 0; y < in.h; ++y)
            for (int x = 0; x < in.w; ++x)
                out.px[size_t(y * in.w + x)] = in.px[size_t((in.h - 1 - y) * in.w + x)];
        return out;
    };
    const auto turret = [&](bool firing, bool eyeOn) {
        Pic p(34, 40);
        slab(p, 13, 16, 21, 36, kGray, 6, 2);
        slab(p, 6, 34, 28, 40, kGray, 5, 2);
        turretHead(p, 2, firing, eyeOn);
        edge(p);
        return p;
    };
    const auto ceilingTurret = [&](bool firing, bool eyeOn) {
        Pic p(34, 32);
        slab(p, 13, 14, 21, 32, kGray, 6, 2);
        turretHead(p, 0, firing, eyeOn);
        edge(p);
        return flipped(p);
    };
    const auto turretWreck = [&](int stage) {
        Pic p(36, 20);
        slab(p, 2, 12, 34, 20, kGray, 4, 2);
        slab(p, 8, 6, 24, 14, kGray, 5, 2);
        for (int s = 0; s < 4; ++s)
            paint::line(p, 6 + float(s) * 7, 12, 9 + float(s) * 7, 4, 1, rampIndex(kGray, 2));
        if (stage < 2)
            glowBall(p, 18, 8, 6 - float(stage) * 2, glow::kWhite, glow::kYellow, glow::kOrange);
        edge(p);
        return p;
    };
    standing("TURRET", turret(false, false));
    standing("TURRET2", turret(false, true));
    standing("TURRET_FIRE", turret(true, true), true);
    standing("TURRET_DIE1", turretWreck(0), true);
    standing("TURRET_DIE2", turretWreck(1));
    standing("TURRET_DEAD", turretWreck(2));
    standing("CTURRET", ceilingTurret(false, false));
    standing("CTURRET2", ceilingTurret(false, true));
    standing("CTURRET_FIRE", ceilingTurret(true, true), true);
    standing("CTURRET_DIE1", turretWreck(0), true);
    standing("CTURRET_DIE2", turretWreck(1));
    standing("CTURRET_DEAD", turretWreck(2));

    // The acid dripper: a nozzle in the ceiling, a green drop at its tip until it falls; and the drop, and its
    // splash.
    for (int full = 0; full < 2; ++full) {
        Pic p(14, 16);
        slab(p, 1, 0, 13, 4, kRust, 6, 2);
        poly(p, {3, 4, 11, 4, 8, 10, 6, 10}, kRust, 7, 2);
        if (full)
            glowBall(p, 7, 12, 2.5f, glow::kPaleGreen, glow::kGreen, glow::kGreen);
        edge(p);
        standing(full ? "DRIPPER" : "DRIPPER_EMPTY", p, full != 0);
    }
    {
        Pic p(8, 10);
        glowBall(p, 4, 6, 3, glow::kPaleGreen, glow::kGreen, glow::kGreen);
        poly(p, {3, 4, 5, 4, 4, 0}, kGreen, 12, 1);
        floating("DRIP", p);
    }
    for (int i = 0; i < 2; ++i) {
        Pic p(20, 10);
        for (int s = 0; s < 5; ++s)
            glowBall(p, 3 + float(s) * 3.5f, 6 - float((s + i) % 3) - float(i) * 2, 1.5f, glow::kPaleGreen,
                     glow::kGreen, glow::kGreen);
        floating(i ? "DRIP_HIT2" : "DRIP_HIT1", p);
    }

    // Projectiles and explosions.
    for (int i = 0; i < 2; ++i) {
        floating("BOLT" + std::to_string(i + 1), smallFlash(i, glow::kPaleGreen, glow::kGreen, glow::kCyan));
        floating("PLASMA" + std::to_string(i + 1), smallFlash(i, glow::kWhite, glow::kPaleBlue, glow::kBlue));
    }
    for (int i = 0; i < 3; ++i) {
        floating("BOLT_HIT" + std::to_string(i + 1), smallFlash(i + 1, glow::kPaleGreen, glow::kGreen, glow::kCyan));
        floating("PLASMA_HIT" + std::to_string(i + 1), smallFlash(i + 1, glow::kWhite, glow::kPaleBlue, glow::kBlue));
        floating("BOOM" + std::to_string(i + 1), boom(i));
    }
    {
        Pic r(16, 16);
        ball(r, 8, 8, 5, 5, kGray, 9, 3);
        glowBall(r, 8, 8, 2.5f, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        floating("ROCKET", r);
        Pic r2 = r;
        glowBall(r2, 8, 8, 3.5f, glow::kPaleYellow, glow::kOrange, glow::kRedOrange);
        floating("ROCKET2", r2);
    }
    for (int i = 0; i < 4; ++i) {
        Pic p(16, 16);
        if (i == 0)
            glowBall(p, 8, 8, 3, glow::kWhite, glow::kPaleYellow, glow::kOrange);
        ball(p, 8, 8 - float(i), 2 + float(i), 2 + float(i), kGray, 10 - float(i), 2);
        floating("PUFF" + std::to_string(i + 1), p, i == 0);
    }
    for (int i = 0; i < 3; ++i) {
        Pic p(16, 16);
        for (int d = 0; d < 5; ++d)
            paint::ellipse(p, 8 + (paint::hash(d, i, 41) - 0.5f) * float(4 + i * 4),
                           8 + float(i) * 2 + (paint::hash(d, i, 42) - 0.5f) * 6, 1.5f, 1.5f,
                           [](float, float) { return rampIndex(kRed, 6); });
        floating("BLOOD" + std::to_string(i + 1), p, false);
    }
    for (int i = 0; i < 4; ++i) {
        Pic p(40, 64);
        for (int s = 0; s < 18; ++s) {
            const float x = 20 + (paint::hash(s, i, 51) - 0.5f) * float(10 + i * 6);
            const float y = 60 - paint::hash(s, i, 52) * float(20 + i * 10);
            glowBall(p, x, y, 1 + float(i % 2), glow::kWhite, glow::kPaleGreen, glow::kGreen);
        }
        glowBall(p, 20, 56 - float(i) * 6, 4 + float(i), glow::kPaleGreen, glow::kGreen, glow::kCyan);
        standing("FOG" + std::to_string(i + 1), p, true);
    }

    // Pickups.
    standing("VIAL", vial(false));
    standing("VIAL2", vial(true));
    standing("STIMPACK", medBox(14, 12));
    standing("MEDKIT", medBox(26, 18));
    standing("SHARD", shard(false), true);
    standing("SHARD2", shard(true), true);
    standing("VEST", armorVest(kGreen, false));
    standing("VEST2", armorVest(kGreen, true));
    standing("PLATE", armorVest(kBlue, false));
    standing("PLATE2", armorVest(kBlue, true));
    standing("CLIP", ammoClip());
    standing("BULLET_BOX", boxOf(24, 16, kOlive, kYellow));
    standing("SHELLS", shells(2));
    standing("SHELL_BOX", boxOf(26, 16, kRed, kGray));
    standing("CELL", cell(12, 12), true);
    standing("CELL_PACK", cell(26, 18), true);
    standing("ROCKET_AMMO", rocketAmmo(false));
    {
        Pic p(36, 22);
        slab(p, 0, 6, 36, 22, kOlive, 5, 2);
        for (int i = 0; i < 4; ++i)
            ball(p, 6 + float(i) * 8, 6, 3, 3, kRed, 7, 2);
        edge(p);
        standing("ROCKET_BOX", p);
    }
    {
        Pic p(24, 26);
        ball(p, 12, 15, 11, 11, kBrown, 7, 3);
        slab(p, 6, 14, 18, 24, kBrown, 5, 2);
        paint::rect(p, 9, 2, 15, 4, rampIndex(kBrown, 4));
        paint::rect(p, 4, 12, 20, 13, rampIndex(kBrown, 3));
        edge(p);
        standing("BACKPACK", p);
    }
    standing("W_SCATTER", gunPickup(40, kBrown, 18, false));
    standing("W_RIFLE", gunPickup(44, kNavy, 16, true));
    standing("W_PLASMA", gunPickup(40, kTeal, 10, false));
    standing("W_LAUNCHER", gunPickup(50, kOlive, 6, false));
    for (auto [name, ramp] : {std::pair{"RED", kRed}, {"BLUE", kBlue}, {"YELLOW", kYellow}}) {
        standing(std::string("KEY_") + name, keycard(ramp, false), true);
        standing(std::string("KEY_") + name + "2", keycard(ramp, true), true);
    }
    {
        Pic p(28, 44);
        ball(p, 14, 8, 7, 7, kYellow, 9, 3);
        paint::rect(p, 9, 6, 19, 10, glow::kCyan);
        slab(p, 4, 15, 24, 32, kYellow, 9, 3);
        slab(p, 5, 32, 13, 44, kYellow, 7, 3);
        slab(p, 15, 32, 23, 44, kYellow, 7, 3);
        paint::rect(p, 4, 24, 24, 25, rampIndex(kGray, 3));
        edge(p);
        standing("SUIT", p);
    }
    for (int i = 0; i < 2; ++i) {
        Pic p(16, 22);
        slab(p, 0, 2, 16, 22, kGray, 6, 2);
        paint::rect(p, 2, 4, 13, 14, i ? glow::kPaleGreen : glow::kGreen);
        paint::line(p, 3, 9, 12, 9, 1, i ? glow::kGreen : glow::kPaleGreen);
        standing(i ? "SCANNER2" : "SCANNER", p, true);
    }
    for (int i = 0; i < 2; ++i) {
        Pic p(26, 30);
        slab(p, 4, 22, 22, 30, kGray, 6, 2);
        glowBall(p, 13, 12, i ? 11.0f : 10.0f, glow::kWhite, glow::kPaleBlue, glow::kBlue);
        standing(i ? "SHIELD2" : "SHIELD", p, true);
    }
    // Light goggles: two green lenses on a strap, the lenses glinting by turns.
    for (int i = 0; i < 2; ++i) {
        Pic p(30, 14);
        slab(p, 0, 5, 30, 8, kGray, 4, 2);
        ball(p, 8, 7, 6, 6, kGray, 7, 2);
        ball(p, 22, 7, 6, 6, kGray, 7, 2);
        glowBall(p, 8, 7, 4, i ? glow::kWhite : glow::kPaleGreen, glow::kPaleGreen, glow::kGreen);
        glowBall(p, 22, 7, 4, i ? glow::kPaleGreen : glow::kWhite, glow::kPaleGreen, glow::kGreen);
        standing(i ? "GOGGLES2" : "GOGGLES", p, true);
    }
    // A cloak: a dark fold of cloth with a shimmer moving over it, drawn half see-through.
    for (int i = 0; i < 2; ++i) {
        Pic p(26, 34);
        ball(p, 13, 10, 8, 8, kNavy, 6, 2);
        slab(p, 4, 12, 22, 34, kNavy, 6, 2);
        for (int s = 0; s < 6; ++s)
            paint::line(p, 6 + float(s) * 3, 14 + float((s + i) % 3) * 4, 8 + float(s) * 3, 32, 1,
                        (s + i) % 2 ? glow::kPaleBlue : glow::kBlue);
        standing(i ? "CLOAK2" : "CLOAK", p, true);
    }
    // Treasure: a credit chip, a gold bar, a jewel glinting by turns, and a strongbox.
    {
        Pic p(14, 10);
        slab(p, 0, 2, 14, 10, kTeal, 7, 2);
        paint::rect(p, 3, 4, 7, 7, rampIndex(kYellow, 12));
        edge(p);
        standing("CHIP", p);
    }
    {
        Pic p(22, 10);
        poly(p, {4, 0, 18, 0, 22, 10, 0, 10}, kYellow, 9, 3);
        paint::line(p, 5, 2, 17, 2, 1, glow::kPaleYellow);
        edge(p);
        standing("GOLDBAR", p);
    }
    for (int i = 0; i < 2; ++i) {
        Pic p(16, 16);
        poly(p, {8, 0, 16, 6, 8, 16, 0, 6}, kPurple, 9, 3);
        glowBall(p, i ? 10 : 6, 5, 2, glow::kWhite, glow::kWhite, glow::kMagenta);
        edge(p);
        standing(i ? "JEWEL2" : "JEWEL", p, true);
    }
    {
        Pic p(26, 20);
        slab(p, 0, 4, 26, 20, kBrown, 7, 3);
        slab(p, 0, 0, 26, 6, kBrown, 9, 2);
        paint::rect(p, 0, 8, 25, 9, rampIndex(kGray, 10));
        paint::rect(p, 11, 6, 15, 12, rampIndex(kYellow, 11));
        edge(p);
        standing("STRONGBOX", p);
    }
    // A field kit: an olive pouch with a strap and a green cross, small enough to carry.
    {
        Pic p(18, 16);
        slab(p, 0, 3, 18, 16, kOlive, 7, 2);
        paint::rect(p, 2, 0, 15, 2, rampIndex(kBrown, 6));
        paint::rect(p, 8, 6, 9, 13, rampIndex(kGreen, 11));
        paint::rect(p, 5, 9, 12, 10, rampIndex(kGreen, 11));
        edge(p);
        standing("FIELDKIT", p);
    }
    // A shield charge: a small blue cell on a grey cap, pulsing.
    for (int i = 0; i < 2; ++i) {
        Pic p(14, 22);
        slab(p, 2, 16, 12, 22, kGray, 6, 2);
        glowBall(p, 7, 9, i ? 6.0f : 5.0f, glow::kWhite, glow::kPaleBlue, glow::kBlue);
        standing(i ? "SCHARGE2" : "SCHARGE", p, true);
    }
    // An extra life: a glowing heart that beats.
    for (int i = 0; i < 2; ++i) {
        Pic p(20, 20);
        const float r = i ? 5.5f : 5.0f;
        glowBall(p, 6, 7, r, glow::kWhite, glow::kRedOrange, glow::kRed);
        glowBall(p, 14, 7, r, glow::kWhite, glow::kRedOrange, glow::kRed);
        poly(p, {1, 9, 19, 9, 10, 19}, kRed, 12, 2);
        standing(i ? "LIFE2" : "LIFE", p, true);
    }
    {
        Pic p(10, 22);
        slab(p, 2, 6, 8, 18, kRed, 8, 3);
        paint::rect(p, 4, 0, 5, 6, rampIndex(kGray, 12));
        paint::rect(p, 1, 18, 8, 21, rampIndex(kGray, 8));
        edge(p);
        standing("ADRENALINE", p);
    }

    // Decorations.
    standing("BARREL", barrel(false));
    standing("BARREL2", barrel(true));
    {
        Pic p = barrel(true);
        for (int i = 0; i < 5; ++i)
            paint::line(p, 13, 22, 13 + (paint::hash(i, 0, 61) - 0.5f) * 24, 22 + (paint::hash(i, 1, 61) - 0.5f) * 36,
                        1, glow::kOrange);
        standing("BARREL_BOOM1", p, true);
    }
    {
        Pic p(16, 64);
        slab(p, 6, 12, 10, 60, kGray, 6, 2);
        slab(p, 2, 60, 14, 64, kGray, 4, 2);
        glowBall(p, 8, 7, 7, glow::kWhite, glow::kPaleYellow, glow::kYellow);
        standing("LAMP", p, true);
    }
    {
        // Its post snapped, the bulb gone, glass about its foot.
        Pic p(24, 40);
        slab(p, 10, 14, 14, 36, kGray, 6, 2);
        paint::line(p, 12, 14, 19, 8, 3, rampIndex(kGray, 5));
        slab(p, 6, 36, 18, 40, kGray, 4, 2);
        for (int i = 0; i < 7; ++i)
            paint::rect(p, int(2 + paint::hash(i, 0, 81) * 19), int(36 + paint::hash(i, 1, 81) * 3),
                        int(3 + paint::hash(i, 0, 81) * 19), int(37 + paint::hash(i, 1, 81) * 3),
                        rampIndex(kTeal, 10 + i % 3));
        edge(p);
        standing("LAMP_BROKEN", p);
    }
    {
        Pic p(32, 64);
        slab(p, 4, 0, 28, 64, kGray, 8, 4);
        paint::rect(p, 13, 6, 18, 56, glow::kPaleBlue);
        slab(p, 2, 0, 30, 6, kGray, 6, 2);
        slab(p, 2, 58, 30, 64, kGray, 6, 2);
        standing("COLUMN", p);
    }
    {
        Pic p(28, 48);
        slab(p, 6, 34, 22, 48, kBrown, 6, 3);
        for (int l = 0; l < 9; ++l) {
            const float a = -kPi / 2 + (float(l) - 4) * 0.35f;
            const float len = 16 + paint::hash(l, 0, 71) * 10;
            paint::line(p, 14, 34, 14 + maths::cos(a) * len * 0.7f, 34 + maths::sin(a) * len, 3,
                        rampIndex(kGreen, 5 + l % 4));
        }
        edge(p);
        standing("PLANT", p);
    }
    {
        // The pot in pieces and the leaves strewn flat.
        Pic p(32, 16);
        poly(p, {4, 16, 12, 16, 10, 8, 5, 10}, kBrown, 6, 3);
        poly(p, {16, 16, 27, 16, 25, 10, 18, 9}, kBrown, 5, 3);
        slab(p, 8, 13, 22, 16, kBrown, 3, 2);
        for (int l = 0; l < 6; ++l) {
            const float x = 3 + float(l) * 5;
            paint::line(p, x, 15, x + 4 + paint::hash(l, 0, 83) * 4, 11 + paint::hash(l, 1, 83) * 3, 2,
                        rampIndex(kGreen, 4 + l % 4));
        }
        edge(p);
        standing("PLANT_BROKEN", p);
    }
    {
        Pic p(32, 32);
        slab(p, 0, 0, 32, 32, kBrown, 8, 2);
        paint::rect(p, 0, 0, 31, 2, rampIndex(kBrown, 4));
        paint::rect(p, 0, 15, 31, 17, rampIndex(kBrown, 4));
        paint::line(p, 2, 2, 29, 15, 2, rampIndex(kBrown, 5));
        edge(p);
        standing("CRATE_SMALL", p);
    }
    {
        // Split boards in a heap.
        Pic p(36, 14);
        for (int i = 0; i < 6; ++i) {
            const float x = 2 + float(i) * 5;
            const float lean = (paint::hash(i, 0, 85) - 0.5f) * 10;
            paint::line(p, x, 14, x + 6 + lean, 6 + paint::hash(i, 1, 85) * 5, 3, rampIndex(kBrown, 6 + i % 3));
        }
        slab(p, 4, 11, 32, 14, kBrown, 5, 2);
        edge(p);
        standing("CRATE_BROKEN", p);
    }
    {
        Pic p(16, 32);
        paint::line(p, 8, 0, 8, 18, 1, rampIndex(kGray, 4));
        poly(p, {2, 26, 14, 26, 11, 18, 5, 18}, kGray, 7, 2);
        glowBall(p, 8, 28, 4, glow::kWhite, glow::kPaleYellow, glow::kYellow);
        standing("HANGING_LIGHT", p, true);
    }
    {
        Pic p(24, 48);
        for (int i = 0; i < 3; ++i)
            slab(p, 2 + float(i) * 7, 0, 7 + float(i) * 7, 36 + float(i) * 5, kRust, 7, 3);
        edge(p);
        standing("HANGING_PIPES", p);
    }
    {
        Pic p(36, 10);
        bloodPool(p, 18, 6, 17, 4);
        standing("BLOOD_POOL", p);
    }
    {
        Pic p(32, 12);
        for (int i = 0; i < 4; ++i)
            paint::line(p, 4 + float(i) * 6, 10, 10 + float(i) * 5, 6 - float(i % 2) * 3, 2, rampIndex(kTan, 12));
        ball(p, 26, 7, 4, 4, kTan, 12, 2);
        edge(p);
        standing("BONES", p);
    }
    for (int i = 0; i < 3; ++i) {
        Pic p(20, 56);
        slab(p, 7, 26, 13, 56, kGray, 5, 2);
        poly(p, {2, 26, 18, 26, 15, 30, 5, 30}, kGray, 7, 2);
        const Pic f = fire(i);
        for (int y = 0; y < f.h; ++y)
            for (int x = 0; x < f.w; ++x)
                if (const uint8_t c = f.px[size_t(y * f.w + x)]; c != kTransparent)
                    p.put(x, y, c);
        standing("TORCH" + std::to_string(i + 1), p, true);
    }
    standing("TERMINAL", terminal(false), true);
    standing("TERMINAL2", terminal(true), true);
    standing("HEALTH_STATION", station(glow::kRed, true, false, false), true);
    standing("HEALTH_STATION2", station(glow::kRed, true, true, false), true);
    standing("HEALTH_STATION_EMPTY", station(glow::kRed, true, false, true));
    standing("AMMO_STATION", station(glow::kYellow, false, false, false), true);
    standing("AMMO_STATION2", station(glow::kYellow, false, true, false), true);
    standing("AMMO_STATION_EMPTY", station(glow::kYellow, false, false, true));
    standing("PLAYER_START", personMarker(rampIndex(kGreen, 9), true));
    // The other players' starts in their colours, as their figures have them.
    standing("PLAYER2_START", personMarker(rampIndex(kRed, 9), true));
    standing("PLAYER3_START", personMarker(rampIndex(kBlue, 9), true));
    standing("PLAYER4_START", personMarker(rampIndex(kYellow, 9), true));
    standing("DM_START", personMarker(rampIndex(kPurple, 10), true));
    standing("TELEPORT_DEST", personMarker(glow::kPaleGreen, false), true);

    // Weapons, drawn over the view.
    const char *names[] = {"FIST", "PISTOL", "SCATTER", "RIFLE", "PLASMAGUN", "LAUNCHER"};
    for (int k = 0; k < 6; ++k) {
        const std::string n = names[k];
        put(n, handGun(k, 0), 60, 110);
        put(n + (k == 0 ? "_HIT" : "_FIRE"), handGun(k, 1), 60, 110, k != 0);
    }
    put("SCATTER_PUMP", handGun(2, 2), 60, 110);

    // What's shown for a frame no picture has.
    Pic missing(16, 16);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            missing.put(x, y, ((x / 4 + y / 4) % 2) ? glow::kMagenta : rampIndex(kGray, 1));
    _missing = toFrame(missing, 8, 16, true);
}

void SpriteSet::add(const std::string &name, SpriteFrame frame) {
    _frames[upper(name)] = std::move(frame);
}

void SpriteSet::loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings) {
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return;
    std::vector<std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(dir, ec))
        if (entry.is_regular_file(ec)) {
            const std::string ext = fs::toLower(entry.path().extension().string());
            if (ext == ".png" || ext == ".tga" || ext == ".bmp")
                files.push_back(entry.path());
        }
    std::stable_sort(files.begin(), files.end());
    // A project's picture of a frame stands for it from every side, unless the project gives that side too: the
    // built-in frame's other views would be another thing's.
    std::set<std::string> stems;
    for (const auto &file : files)
        stems.insert(upper(file.stem().string()));
    for (const std::string &stem : stems)
        if (stem.find('@') == std::string::npos)
            for (int v = 2; v <= 8; ++v)
                if (!stems.count(viewName(stem, v)))
                    _frames.erase(viewName(stem, v));
    for (const auto &file : files) {
        std::ifstream in(file, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        image::Image img;
        if (Error e = image::decode(data, img)) {
            warnings.push_back(file.filename().string() + ": " + e.message);
            continue;
        }
        if (img.w > 1024 || img.h > 1024) {
            warnings.push_back(file.filename().string() + ": larger than 1024 pixels a side");
            continue;
        }
        Pic p(img.w, img.h);
        bool glows = true;
        for (int y = 0; y < img.h; ++y)
            for (int x = 0; x < img.w; ++x) {
                const uint8_t *px = img.pixel(x, y);
                if (px[3] < 128)
                    continue;
                const uint8_t c = _palette.quantize({px[0], px[1], px[2]});
                p.put(x, y, c == kTransparent ? rampIndex(kGray, 1) : c);
                glows = glows && c >= kFullbright;
            }
        add(upper(file.stem().string()), toFrame(p, img.w / 2, img.h, glows));
    }
}

std::string playerFrame(std::string_view frame, int colour) {
    constexpr std::string_view kStem = "PLAYER_";
    if (colour <= 0 || colour >= kPlayerColours || !frame.starts_with(kStem))
        return std::string(frame);
    return "PLAYER" + std::to_string(colour + 1) + "_" + std::string(frame.substr(kStem.size()));
}

std::string viewName(std::string_view frame, int view) {
    return upper(frame) + "@" + std::to_string(view);
}

int viewFrom(Vec2 thing, float facing, Vec2 eye) {
    if (length(eye - thing) < 0.01f)
        return 1;
    const float rel = wrapAngle(angleOf(eye - thing) - facing);
    const int step = int(std::floor(rel / (kPi / 4) + 0.5f));
    return (step % 8 + 8) % 8 + 1;
}

const SpriteFrame &SpriteSet::view(std::string_view name, int view, bool &flip) const {
    flip = false;
    if (view >= 2 && view <= 8) {
        if (const auto it = _frames.find(viewName(name, view)); it != _frames.end())
            return it->second;
        if (const auto it = _frames.find(viewName(name, 10 - view)); it != _frames.end()) {
            flip = view != 5;
            return it->second;
        }
    }
    return get(name);
}

const SpriteFrame &SpriteSet::get(std::string_view name) const {
    const auto it = _frames.find(name);
    if (it != _frames.end())
        return it->second;
    const auto up = _frames.find(upper(name));
    return up != _frames.end() ? up->second : _missing;
}

bool SpriteSet::has(std::string_view name) const {
    return _frames.find(upper(name)) != _frames.end();
}

std::vector<std::string> SpriteSet::names() const {
    std::vector<std::string> out;
    for (const auto &[name, frame] : _frames)
        out.push_back(name);
    return out;
}

} // namespace reluva::strata
