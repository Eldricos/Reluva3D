// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The built-in textures are painted here, by code, rather than kept as
// pictures: Strata ships no art of anyone else's, and a project needs none
// of its own to start with.

#include "engines/strata/content/textures.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/text.h"
#include "engines/strata/content/paint.h"
#include "engines/strata/world/level.h"
#include "image/image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>
#include <tuple>

namespace reluva::strata {

using paint::Pic;

namespace {

bool powerOfTwo(int v) {
    return v > 0 && (v & (v - 1)) == 0;
}

int log2Of(int v) {
    int s = 0;
    while ((1 << s) < v)
        ++s;
    return s;
}

std::string upper(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return out;
}

// The picture's pixels, column by column.
std::vector<uint8_t> columns(const Pic &p) {
    std::vector<uint8_t> out(p.px.size());
    for (int x = 0; x < p.w; ++x)
        for (int y = 0; y < p.h; ++y)
            out[size_t(x * p.h + y)] = p.px[size_t(y * p.w + x)];
    return out;
}

Texture make(std::string name, const std::vector<Pic> &frames, int frameTicks = 8) {
    Texture t;
    t.name = std::move(name);
    t.width = frames[0].w;
    t.height = frames[0].h;
    t.heightShift = log2Of(t.height);
    t.frameTicks = frameTicks;
    for (const Pic &p : frames) {
        t.frames.push_back(columns(p));
        t.masked = t.masked || std::find(p.px.begin(), p.px.end(), kTransparent) != p.px.end();
    }
    return t;
}

// A wall of bricks `bw` x `bh` with mortar between, every other course
// shifted by half a brick.
void bricks(Pic &p, Ramp ramp, int bw, int bh, Ramp mortar, float base, uint32_t seed) {
    for (int y = 0; y < p.h; ++y) {
        const int course = y / bh;
        const int shift = (course & 1) ? bw / 2 : 0;
        for (int x = 0; x < p.w; ++x) {
            const int bx = (x + shift) % p.w;
            const int brick = bx / bw;
            const int lx = bx % bw;
            const int ly = y % bh;
            const float n = paint::fbm(float(x), float(y), 8, p.w / 8, 3, seed);
            if (lx < 2 || ly < 2) {
                p.at(x, y) = paint::shade(mortar, 6 + n * 3, x, y);
                continue;
            }
            float s = base + paint::hash(brick, course, seed) * 2.5f - 1.25f + (n - 0.5f) * 3;
            if (lx == 2 || ly == 2)
                s += 1.5f;
            if (lx == bw - 1 || ly == bh - 1)
                s -= 1.5f;
            p.at(x, y) = paint::shade(ramp, s, x, y);
        }
    }
}

void blocks(Pic &p, Ramp ramp, int bw, int bh, float base, uint32_t seed) {
    for (int y = 0; y < p.h; ++y) {
        const int course = y / bh;
        const int shift = (course & 1) ? bw / 3 : 0;
        for (int x = 0; x < p.w; ++x) {
            const int bx = (x + shift) % p.w;
            const int lx = bx % bw;
            const int ly = y % bh;
            const float n = paint::fbm(float(x), float(y), 16, p.w / 16, 4, seed);
            float s = base + (n - 0.5f) * 4 + paint::hash(bx / bw, course, seed) * 2 - 1;
            if (lx == 0 || ly == 0)
                s = base - 4;
            else if (lx == 1 || ly == 1)
                s += 2;
            else if (lx == bw - 1 || ly == bh - 1)
                s -= 2;
            p.at(x, y) = paint::shade(ramp, s, x, y);
        }
    }
}

void noiseFill(Pic &p, Ramp ramp, float base, float spread, float cell, uint32_t seed) {
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const float n = paint::fbm(float(x), float(y), cell, int(float(p.w) / cell), 4, seed);
            p.at(x, y) = paint::shade(ramp, base + (n - 0.5f) * spread, x, y);
        }
}

void rivet(Pic &p, int x, int y, Ramp ramp) {
    p.at(x, y) = rampIndex(ramp, 13);
    p.at(x + 1, y) = rampIndex(ramp, 10);
    p.at(x, y + 1) = rampIndex(ramp, 9);
    p.at(x + 1, y + 1) = rampIndex(ramp, 4);
}

// Steel plates, `ph` tall, with seams and rivets at their corners.
void plates(Pic &p, Ramp ramp, int pw, int ph, float base, uint32_t seed) {
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const float n = paint::fbm(float(x), float(y), 16, p.w / 16, 3, seed);
            float s = base + (n - 0.5f) * 1.5f + float(y % ph) / float(ph) * -1.0f;
            const int lx = x % pw;
            const int ly = y % ph;
            if (lx == 0 || ly == 0)
                s = base - 5;
            else if (lx == 1 || ly == 1)
                s += 2;
            p.at(x, y) = paint::shade(ramp, s, x, y);
        }
    for (int y = 0; y < p.h; y += ph)
        for (int x = 0; x < p.w; x += pw) {
            rivet(p, x + 4, y + 4, ramp);
            rivet(p, x + pw - 5, y + 4, ramp);
            rivet(p, x + 4, y + ph - 5, ramp);
            rivet(p, x + pw - 5, y + ph - 5, ramp);
        }
}

void rust(Pic &p, float amount, uint32_t seed) {
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const float n = paint::fbm(float(x), float(y), 16, p.w / 16, 4, seed);
            if (n > 1 - amount)
                p.at(x, y) = paint::shade(kRust, 5 + (n - (1 - amount)) / amount * 5, x, y);
        }
}

Pic brick(Ramp ramp, float base, uint32_t seed) {
    Pic p(64, 64);
    bricks(p, ramp, 32, 16, kTan, base, seed);
    return p;
}

Pic tech() {
    Pic p(64, 128);
    plates(p, kNavy, 64, 32, 9, 11);
    // A vent: dark slots with a lit edge.
    for (int y = 40; y < 64; y += 4)
        for (int x = 10; x < 54; ++x) {
            p.at(x, y) = rampIndex(kGray, 2);
            p.at(x, y + 1) = rampIndex(kGray, 3);
            p.at(x, y + 2) = rampIndex(kNavy, 12);
        }
    // A strip of lights.
    for (int i = 0; i < 6; ++i) {
        const uint8_t c = i % 3 == 0 ? glow::kGreen : i % 3 == 1 ? glow::kYellow : glow::kRed;
        paint::rect(p, 9 + i * 8, 84, 13 + i * 8, 87, c);
        paint::rect(p, 8 + i * 8, 83, 14 + i * 8, 83, rampIndex(kGray, 3));
    }
    // A conduit along the bottom.
    for (int x = 0; x < 64; ++x)
        for (int y = 104; y < 116; ++y)
            p.at(x, y) = paint::shade(kGray, 6 + 5 * float(maths::sin(float(y - 104) / 12 * 3.14159f)), x, y);
    return p;
}

std::vector<Pic> computer() {
    std::vector<Pic> frames;
    for (int f = 0; f < 4; ++f) {
        Pic p(64, 64);
        plates(p, kGray, 64, 64, 7, 21);
        paint::rect(p, 6, 6, 57, 41, rampIndex(kGray, 2));
        paint::rect(p, 8, 8, 55, 39, rampIndex(kTeal, 1));
        for (int row = 0; row < 7; ++row) {
            const int len = 8 + int(paint::hash(row, f, 5) * 36);
            for (int x = 10; x < 10 + len; ++x)
                if (paint::hash(x, row * 7 + f, 9) > 0.3f)
                    p.at(x, 10 + row * 4) = (row + f) % 5 == 0 ? glow::kPaleGreen : glow::kGreen;
        }
        for (int i = 0; i < 5; ++i) {
            const bool on = paint::hash(i, f, 31) > 0.45f;
            const uint8_t c = i == 4 ? glow::kRed : glow::kYellow;
            paint::rect(p, 10 + i * 10, 48, 14 + i * 10, 51, on ? c : rampIndex(kGray, 4));
        }
        for (int x = 8; x < 56; ++x)
            p.at(x, 56) = rampIndex(kGray, 3);
        frames.push_back(std::move(p));
    }
    return frames;
}

Pic wood(bool horizontal) {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int a = horizontal ? y : x;
            const int b = horizontal ? x : y;
            const int plank = a / 16;
            const int la = a % 16;
            const float grain = paint::valueNoise(float(a) * 4, float(b) / 2, 8, 16, uint32_t(plank) + 3);
            float s = 7 + paint::hash(plank, 0, 77) * 2 + (grain - 0.5f) * 3;
            if (la == 0)
                s = 2;
            else if (la == 1)
                s += 1.5f;
            else if (la == 15)
                s -= 1.5f;
            p.at(x, y) = paint::shade(kBrown, s, x, y);
        }
    return p;
}

Pic marble() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const float n = paint::fbm(float(x), float(y), 16, 4, 4, 41);
            const float vein = std::fabs(n - 0.5f);
            float s = 5 + n * 3;
            if (vein < 0.03f)
                s = 11;
            p.at(x, y) = paint::shade(kGreen, s, x, y);
        }
    for (int i = 0; i < 64; ++i) {
        p.at(i, 0) = rampIndex(kGreen, 2);
        p.at(0, i) = rampIndex(kGreen, 2);
    }
    return p;
}

void tilesOn(Pic &p, Ramp ramp, float base, int size, Ramp grout, float groutShade, uint32_t seed) {
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const float n = paint::fbm(float(x), float(y), 16, p.w / 16, 2, seed);
            float s = base + (n - 0.5f) * 1.2f;
            if (x % size == 0 || y % size == 0) {
                p.at(x, y) = paint::shade(grout, groutShade, x, y);
                continue;
            }
            if (x % size == 1 || y % size == 1)
                s += 0.8f;
            p.at(x, y) = paint::shade(ramp, s, x, y);
        }
}

Pic tiles(Ramp ramp, float base, int size, Ramp grout, float groutShade, uint32_t seed) {
    Pic p(64, 64);
    tilesOn(p, ramp, base, size, grout, groutShade, seed);
    return p;
}

Pic labStripe() {
    Pic p = tiles(kGray, 13, 16, kGray, 9, 61);
    for (int y = 26; y < 38; ++y)
        for (int x = 0; x < 64; ++x)
            p.at(x, y) = paint::shade(kBlue, y == 26 || y == 37 ? 4 : 8, x, y);
    return p;
}

Pic bluePanel() {
    Pic p(64, 64);
    plates(p, kBlue, 64, 64, 5, 71);
    for (int y = 10; y < 54; ++y)
        for (int x = 10; x < 54; ++x) {
            float s = 4;
            if (x == 10 || y == 10)
                s = 2;
            else if (x == 53 || y == 53)
                s = 8;
            p.at(x, y) = paint::shade(kBlue, s, x, y);
        }
    paint::rect(p, 28, 28, 35, 35, rampIndex(kNavy, 3));
    paint::rect(p, 30, 30, 33, 33, glow::kPaleBlue);
    return p;
}

Pic support() {
    Pic p(32, 128);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 32; ++x) {
            float s = 4;
            if (x >= 6 && x < 26)
                s = 7 + float(maths::sin(float(x - 6) / 20 * 3.14159f)) * 4;
            if (x == 6 || x == 25)
                s = 3;
            p.at(x, y) = paint::shade(kGray, s, x, y);
        }
    for (int y = 8; y < 128; y += 32) {
        rivet(p, 10, y, kGray);
        rivet(p, 20, y, kGray);
    }
    return p;
}

Pic door(uint8_t lamp, Ramp stripe) {
    Pic p(64, 128);
    plates(p, kNavy, 64, 128, 8, 81);
    for (int y = 0; y < 128; ++y) {
        p.at(31, y) = rampIndex(kGray, 2);
        p.at(32, y) = rampIndex(kNavy, 12);
        for (int x = 0; x < 64; ++x)
            if (x < 3 || x > 60 || y < 3 || y > 124)
                p.at(x, y) = paint::shade(kGray, x < 3 || y < 3 ? 9 : 4, x, y);
    }
    // Hazard stripes along the bottom.
    for (int y = 104; y < 120; ++y)
        for (int x = 3; x < 61; ++x)
            p.at(x, y) = ((x + y) / 6) % 2 ? rampIndex(kYellow, 9) : rampIndex(kGray, 2);
    // Window slits.
    for (int x : {12, 40})
        paint::rect(p, x, 16, x + 11, 22, rampIndex(kGray, 1));
    if (stripe != kGray) {
        for (int y = 56; y < 68; ++y)
            for (int x = 3; x < 61; ++x)
                p.at(x, y) = paint::shade(stripe, y == 56 || y == 67 ? 4 : 9, x, y);
        paint::rect(p, 28, 36, 35, 43, rampIndex(kGray, 2));
        paint::rect(p, 29, 37, 34, 42, lamp);
    }
    return p;
}

Pic doorTrack() {
    Pic p(16, 128);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 16; ++x) {
            float s = x < 3 || x > 12 ? 7 : 3;
            if (x >= 3 && x <= 12 && y % 16 < 2)
                s = 6;
            p.at(x, y) = paint::shade(kGray, s, x, y);
        }
    return p;
}

Pic switchPanel(bool on) {
    Pic p(64, 64);
    plates(p, kGray, 64, 64, 8, 91);
    paint::rect(p, 20, 12, 43, 51, rampIndex(kGray, 3));
    paint::rect(p, 22, 14, 41, 49, rampIndex(kGray, 5));
    // The lever, up when off.
    const int y0 = on ? 32 : 18;
    paint::rect(p, 29, y0, 34, y0 + 14, rampIndex(kGray, 12));
    paint::rect(p, 27, on ? y0 + 12 : y0, 36, on ? y0 + 15 : y0 + 3, rampIndex(kRed, 8));
    paint::rect(p, 26, 54, 37, 57, rampIndex(kGray, 2));
    paint::rect(p, 27, 55, 36, 56, on ? glow::kGreen : glow::kRed);
    return p;
}

Pic exitSign() {
    Pic p(64, 32, rampIndex(kGray, 2));
    for (int x = 0; x < 64; ++x) {
        p.at(x, 0) = rampIndex(kGray, 8);
        p.at(x, 31) = rampIndex(kGray, 4);
    }
    paint::text(p, 8, 6, "EXIT", glow::kRed, 2);
    return p;
}

Pic grate() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int a = (x + y) % 16;
            const int b = (x - y + 64) % 16;
            if (a < 2 || b < 2)
                p.at(x, y) = rampIndex(kGray, a == 0 || b == 0 ? 10 : 6);
        }
    for (int i = 0; i < 64; ++i)
        for (int t = 0; t < 3; ++t) {
            p.at(i, t) = rampIndex(kGray, 8 - t * 2);
            p.at(i, 63 - t) = rampIndex(kGray, 4);
        }
    return p;
}

Pic bars() {
    Pic p(64, 128);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 64; ++x) {
            const int lx = x % 16;
            if (lx >= 6 && lx < 10)
                p.at(x, y) = paint::shade(kGray, 5 + float(lx - 6) * 1.5f, x, y);
            if (y < 6 || (y > 60 && y < 66) || y > 121)
                p.at(x, y) = paint::shade(kGray, y % 8 < 3 ? 9 : 6, x, y);
        }
    return p;
}

// A pane in a frame; broken, only jagged shards along the frame are left.
Pic glass(bool broken) {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int edge = std::min({x, y, 63 - x, 63 - y});
            if (edge < 3) {
                p.at(x, y) = rampIndex(kGray, edge == 0 ? 4 : 8);
                continue;
            }
            // Shards reach in from the frame by 4 to 16 texels, by a noise along it.
            const float reach = 4 + paint::valueNoise(float(x + y) / 3, float(x - y) / 3, 8, 8, 17) * 12;
            if (broken && float(edge) > reach)
                continue;
            const bool streak = (x + 2 * y) % 29 < 2 || (x + 2 * y) % 41 < 1;
            p.at(x, y) = rampIndex(kTeal, streak ? 12 : 8 + int(paint::hash(x / 8, y / 8, 15) * 2));
        }
    return p;
}

// Stone blocks split by cracks: a wall that looks as if a blast would open it.
Pic cracked() {
    Pic p(64, 64);
    blocks(p, kGray, 32, 32, 8, 4);
    const int crack[][2] = {{30, 0}, {26, 12}, {34, 22}, {28, 34}, {38, 44}, {31, 56}, {36, 63}};
    for (size_t i = 0; i + 1 < std::size(crack); ++i) {
        paint::line(p, float(crack[i][0]), float(crack[i][1]), float(crack[i + 1][0]), float(crack[i + 1][1]), 2,
                    rampIndex(kGray, 2));
        paint::line(p, float(crack[i][0]), float(crack[i][1]), float(crack[i + 1][0]), float(crack[i + 1][1]), 1,
                    rampIndex(kGray, 1));
    }
    paint::line(p, 34, 22, 52, 18, 1, rampIndex(kGray, 2));
    paint::line(p, 28, 34, 10, 40, 1, rampIndex(kGray, 2));
    paint::line(p, 38, 44, 56, 50, 1, rampIndex(kGray, 2));
    return p;
}

Pic lightPanel() {
    Pic p(64, 64);
    plates(p, kGray, 64, 64, 6, 101);
    for (int y = 8; y < 56; ++y)
        for (int x = 8; x < 56; ++x) {
            const bool edge = x < 10 || x > 53 || y < 10 || y > 53;
            p.at(x, y) = edge ? glow::kPaleYellow : (x + y) % 12 < 6 ? glow::kWhite : glow::kPaleYellow;
        }
    return p;
}

Pic hazard() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            p.at(x, y) = ((x + y) / 8) % 2 ? paint::shade(kYellow, 9 + paint::hash(x, y, 3), x, y)
                                           : paint::shade(kGray, 2 + paint::hash(x, y, 4), x, y);
    return p;
}

Pic crate() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const float grain = paint::valueNoise(float(x) / 2, float(y) * 3, 8, 16, 5);
            p.at(x, y) = paint::shade(kTan, 6 + (grain - 0.5f) * 3, x, y);
        }
    auto beam = [&](int x0, int y0, int x1, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                p.at(x, y) = paint::shade(kBrown, 8 + paint::hash(x, y, 9), x, y);
    };
    beam(0, 0, 63, 6);
    beam(0, 57, 63, 63);
    beam(0, 0, 6, 63);
    beam(57, 0, 63, 63);
    paint::line(p, 6, 57, 57, 6, 7, rampIndex(kBrown, 8));
    paint::line(p, 6, 57, 57, 6, 1, rampIndex(kBrown, 5));
    for (int x : {3, 60})
        for (int y : {3, 60})
            rivet(p, x, y, kGray);
    return p;
}

Pic pipes() {
    Pic p(64, 64, rampIndex(kGray, 2));
    const int centres[] = {8, 26, 46};
    const int radii[] = {6, 9, 7};
    const Ramp ramps[] = {kRust, kGray, kTeal};
    for (int i = 0; i < 3; ++i)
        for (int y = 0; y < 64; ++y)
            for (int x = centres[i] - radii[i]; x <= centres[i] + radii[i]; ++x) {
                const float d = float(x - centres[i]) / float(radii[i]);
                float s = 4 + (1 - d * d) * 7 - d * 2;
                if (y % 32 < 3)
                    s += 2;
                p.at(x, y) = paint::shade(ramps[i], s, x, y);
            }
    return p;
}

Pic flesh() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const float n = paint::fbm(float(x), float(y), 16, 4, 4, 131);
            const float vein = std::fabs(paint::fbm(float(x), float(y), 32, 2, 3, 133) - 0.5f);
            float s = 6 + (n - 0.5f) * 4;
            Ramp r = kFlesh;
            if (vein < 0.04f) {
                r = kRed;
                s = 5;
            }
            p.at(x, y) = paint::shade(r, s, x, y);
        }
    return p;
}

Pic checker() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const bool dark = ((x / 32) + (y / 32)) % 2;
            float s = (dark ? 5.0f : 10.0f) + paint::hash(x, y, 7) * 0.8f;
            if (x % 32 == 0 || y % 32 == 0)
                s = 3;
            p.at(x, y) = paint::shade(dark ? kGray : kTan, s, x, y);
        }
    return p;
}

Pic floorGrate() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int lx = x % 8;
            const int ly = y % 8;
            float s = 2;
            if (lx < 2 || ly < 2)
                s = lx == 0 || ly == 0 ? 9 : 7;
            p.at(x, y) = paint::shade(kGray, s, x, y);
        }
    return p;
}

Pic diamondPlate() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int lx = x % 16;
            const int ly = y % 16;
            const int bump = (ly < 8) ? lx - 4 - ly / 2 : lx - 4 - (15 - ly) / 2;
            float s = 7 + (paint::hash(x, y, 13) - 0.5f) * 0.8f;
            if (std::abs(bump - 2) < 2 && ly > 1 && ly < 14)
                s = ly < 8 ? 11 : 4;
            p.at(x, y) = paint::shade(kGray, s, x, y);
        }
    return p;
}

void carpetOn(Pic &p, Ramp ramp, float base, uint32_t seed) {
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            float s = base + paint::hash(x, y, seed) * 2.5f +
                      (paint::fbm(float(x), float(y), 8, p.w / 8, 2, seed + 2) - 0.5f) * 2;
            if ((x / 4 + y / 4) % 8 == 0 && x % 4 == 1 && y % 4 == 1)
                s = base + 4;
            p.at(x, y) = paint::shade(ramp, s, x, y);
        }
}

Pic carpet(Ramp ramp) {
    Pic p(64, 64);
    carpetOn(p, ramp, 6, 17);
    return p;
}

Pic acoustic() {
    Pic p = tiles(kTan, 10, 32, kGray, 6, 23);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            if (x % 32 > 2 && y % 32 > 2 && paint::hash(x, y, 29) > 0.92f)
                p.at(x, y) = rampIndex(kTan, 6);
    return p;
}

Pic ceilingLight() {
    Pic p = acoustic();
    for (int y = 12; y < 52; ++y)
        for (int x = 12; x < 52; ++x)
            p.at(x, y) = x < 14 || x > 49 || y < 14 || y > 49 ? rampIndex(kGray, 12) : glow::kWhite;
    return p;
}

// An animated liquid: noise that drifts round, the same after the last frame as before the first.
std::vector<Pic> liquid(Ramp ramp, float base, bool glowing, uint32_t seed) {
    std::vector<Pic> frames;
    for (int f = 0; f < 8; ++f) {
        Pic p(64, 64);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                const float a = paint::fbm(float(x + f * 8), float(y), 16, 4, 3, seed);
                const float b = paint::fbm(float(x), float(y + f * 8), 16, 4, 3, seed + 7);
                const float n = (a + b) / 2;
                if (glowing) {
                    const uint8_t lava[] = {glow::kLavaDark, glow::kLava, glow::kOrange, glow::kLavaBright};
                    const int i = std::clamp(int((n - 0.3f) * 9), 0, 3);
                    p.at(x, y) = n < 0.33f ? paint::shade(kRust, 3 + n * 6, x, y) : lava[i];
                } else {
                    p.at(x, y) = paint::shade(ramp, base + (n - 0.5f) * 8, x, y);
                }
            }
        frames.push_back(std::move(p));
    }
    return frames;
}

std::vector<Pic> teleportPad() {
    std::vector<Pic> frames;
    for (int f = 0; f < 4; ++f) {
        Pic p(64, 64);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                const float dx = float(x) - 31.5f;
                const float dy = float(y) - 31.5f;
                const float r = std::sqrt(dx * dx + dy * dy);
                const int ring = (int(r) / 4 + 4 - f) % 4;
                uint8_t c = rampIndex(kGray, 4);
                if (r < 28)
                    c = ring == 0 ? glow::kMagenta : ring == 1 ? glow::kCyan : rampIndex(kPurple, 4 + ring);
                if (r >= 28 && r < 30)
                    c = rampIndex(kGray, 10);
                p.at(x, y) = c;
            }
        frames.push_back(std::move(p));
    }
    return frames;
}

Pic stepFront() {
    Pic p(64, 16);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 64; ++x)
            p.at(x, y) = y < 3 ? (((x / 8) % 2) ? rampIndex(kYellow, 9) : rampIndex(kGray, 2))
                               : paint::shade(kGray, 6 + paint::hash(x, y, 3), x, y);
    return p;
}

// A sky going round the whole horizon: 1024 texels for a turn.
Pic skyPanorama(int kind) {
    Pic p(1024, 128);
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 1024; ++x) {
            const float t = float(y) / 127;
            uint8_t c;
            if (kind == 0) {
                // Night over a city.
                c = paint::shade(t < 0.6f ? kNavy : kPurple, 1 + t * 5, x, y);
                if (paint::hash(x, y, 1) > 0.996f && t < 0.7f)
                    c = paint::hash(x, y, 2) > 0.5f ? glow::kWhite : glow::kPaleBlue;
            } else if (kind == 1) {
                // Dusk, with clouds.
                const float cloud = paint::fbm(float(x), float(y) * 3, 64, 16, 4, 3);
                c = paint::shade(t < 0.5f ? kPurple : t < 0.8f ? kRed : kOrange, 3 + t * 8, x, y);
                if (cloud > 0.62f)
                    c = paint::shade(kPink, 3 + (cloud - 0.62f) * 20 + t * 3, x, y);
            } else {
                // Overcast.
                const float cloud = paint::fbm(float(x), float(y) * 2, 64, 16, 5, 5);
                c = paint::shade(kGray, 6 + cloud * 6 + t * 2, x, y);
            }
            p.at(x, y) = c;
        }
    // Hills along the horizon, and a city's lit windows on the night one.
    for (int x = 0; x < 1024; ++x) {
        const float hill = paint::fbm(float(x), 0, 128, 8, 4, 9u + uint32_t(kind));
        const int top = 128 - 10 - int(hill * 34);
        for (int y = std::max(top, 0); y < 128; ++y)
            p.at(x, y) = paint::shade(kind == 2 ? kOlive : kind == 1 ? kPurple : kNavy, kind == 2 ? 3 : 1.2f, x, y);
    }
    if (kind == 0)
        for (int b = 0; b < 40; ++b) {
            const int bx = int(paint::hash(b, 0, 11) * 1000);
            const int bw = 10 + int(paint::hash(b, 1, 11) * 18);
            const int bh = 20 + int(paint::hash(b, 2, 11) * 46);
            for (int y = 128 - bh; y < 128; ++y)
                for (int x = bx; x < bx + bw; ++x) {
                    uint8_t c = rampIndex(kGray, 2);
                    if (x % 4 == 1 && y % 5 == 2 && paint::hash(x, y, 12) > 0.55f)
                        c = paint::hash(x, y, 13) > 0.3f ? glow::kPaleYellow : glow::kYellow;
                    p.at(x, y) = c;
                }
        }
    return p;
}

Pic skyMarker() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            p.at(x, y) = paint::shade(kBlue, 9 + float(y) / 32, x, y);
    paint::text(p, 15, 26, "SKY", rampIndex(kGray, 15), 2);
    return p;
}

Pic missing() {
    Pic p(64, 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            p.at(x, y) = ((x / 8) + (y / 8)) % 2 ? glow::kMagenta : rampIndex(kGray, 1);
    return p;
}

// The nearest power of two to `v`, from 1 to 1024.
int nearestPowerOfTwo(int v) {
    int p = 1;
    while (p < 1024 && p * 2 <= v)
        p *= 2;
    if (p < 1024 && v - p > p * 2 - v)
        p *= 2;
    return p;
}

} // namespace

TextureSet::TextureSet(const Palette &palette) : _palette(palette) {
    auto add1 = [this](const char *name, Pic p, TextureUse use = TextureUse::kWall) {
        add(make(name, {std::move(p)}), use);
    };
    add1("BRICK", brick(kRed, 6, 1));
    add1("BRICK_BROWN", brick(kBrown, 7, 2));
    add1("BRICK_GRAY", brick(kGray, 8, 3));
    {
        Pic p(64, 64);
        blocks(p, kGray, 32, 32, 8, 4);
        add1("STONE", std::move(p));
    }
    {
        Pic p(64, 64);
        blocks(p, kTan, 64, 16, 7, 5);
        add1("SANDSTONE", std::move(p));
    }
    {
        Pic p(64, 64);
        plates(p, kGray, 32, 32, 8, 6);
        add1("METAL", std::move(p));
    }
    {
        Pic p(64, 64);
        plates(p, kGray, 64, 32, 7, 7);
        rust(p, 0.35f, 8);
        add1("METAL_RUST", std::move(p));
    }
    add1("TECH", tech());
    add(make("COMPUTER", computer(), 20), TextureUse::kWall);
    add1("WOOD", wood(false));
    {
        Pic p(64, 64);
        noiseFill(p, kGray, 8, 4, 16, 9);
        add1("CONCRETE", std::move(p));
    }
    add1("MARBLE", marble());
    add1("LAB_TILE", tiles(kGray, 13, 16, kGray, 9, 10));
    add1("LAB_STRIPE", labStripe());
    add1("BLUE_PANEL", bluePanel());
    add1("SUPPORT", support());
    add1("DOOR", door(0, kGray));
    add1("DOOR_RED", door(glow::kRed, kRed));
    add1("DOOR_BLUE", door(glow::kBlue, kBlue));
    add1("DOOR_YELLOW", door(glow::kYellow, kYellow));
    add1("DOOR_TRACK", doorTrack());
    add1("SWITCH_OFF", switchPanel(false));
    add1("SWITCH_ON", switchPanel(true));
    add1("EXIT_SIGN", exitSign());
    add1("GRATE", grate());
    add1("BARS", bars());
    add1("LIGHT_PANEL", lightPanel());
    add1("HAZARD", hazard());
    add1("CRATE", crate());
    add1("PIPES", pipes());
    add1("FLESH", flesh());
    add1("STEP", stepFront());
    add1("GLASS", glass(false));
    add1("GLASS_BROKEN", glass(true));
    add1("CRACKED", cracked());

    add1("FLOOR_TILE", checker(), TextureUse::kFlat);
    add1("FLOOR_GRATE", floorGrate(), TextureUse::kFlat);
    add1("FLOOR_PLATE", diamondPlate(), TextureUse::kFlat);
    {
        Pic p(64, 64);
        noiseFill(p, kGray, 6, 4, 16, 33);
        add1("FLOOR_CONCRETE", std::move(p), TextureUse::kFlat);
    }
    add1("FLOOR_WOOD", wood(true), TextureUse::kFlat);
    add1("CARPET_RED", carpet(kRed), TextureUse::kFlat);
    add1("CARPET_BLUE", carpet(kBlue), TextureUse::kFlat);
    {
        Pic p(64, 64);
        noiseFill(p, kBrown, 5, 5, 16, 35);
        add1("DIRT", std::move(p), TextureUse::kFlat);
    }
    {
        Pic p(64, 64);
        noiseFill(p, kGreen, 5, 5, 8, 37);
        add1("GRASS", std::move(p), TextureUse::kFlat);
    }
    add1("CEIL_TILE", acoustic(), TextureUse::kFlat);
    add1("CEIL_LIGHT", ceilingLight(), TextureUse::kFlat);
    {
        Pic p(64, 64);
        plates(p, kNavy, 64, 64, 6, 39);
        add1("CEIL_METAL", std::move(p), TextureUse::kFlat);
    }
    add(make("SLIME", liquid(kGreen, 9, false, 41), 10), TextureUse::kFlat);
    add(make("LAVA", liquid(kRed, 0, true, 43), 10), TextureUse::kFlat);
    add(make("WATER", liquid(kBlue, 8, false, 45), 12), TextureUse::kFlat);
    add(make("TELEPORT", teleportPad(), 6), TextureUse::kFlat);

    add1(kSkyTexture, skyMarker(), TextureUse::kSky);
    _sky = find(kSkyTexture);
    add1("SKY1", skyPanorama(0), TextureUse::kSky);
    add1("SKY2", skyPanorama(1), TextureUse::kSky);
    add1("SKY3", skyPanorama(2), TextureUse::kSky);
}

void TextureSet::add(Texture t, TextureUse use) {
    const auto it = _byName.find(t.name);
    if (it != _byName.end()) {
        // A project's picture in place of a built-in texture keeps its index.
        _textures[size_t(it->second)] = std::move(t);
        return;
    }
    _byName[t.name] = int(_textures.size());
    _textures.push_back(std::move(t));
    _uses.push_back(use);
}

void TextureSet::loadFolder(const std::filesystem::path &dir, std::vector<std::string> &warnings) {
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
    std::map<std::string, std::filesystem::path> byStem;
    for (const auto &file : files)
        byStem.emplace(upper(file.stem().string()), file);

    // A picture in the palette, `w` x `h` (0: its own sides, made powers of two if they aren't).
    const auto read = [&](const std::filesystem::path &file, int w, int h, Pic &out) {
        std::ifstream in(file, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        image::Image img;
        if (Error e = image::decode(data, img)) {
            warnings.push_back(file.filename().string() + ": " + e.message);
            return false;
        }
        if (img.w > 4096 || img.h > 4096) {
            warnings.push_back(file.filename().string() + ": larger than 4096 pixels a side");
            return false;
        }
        if (w == 0) {
            w = powerOfTwo(img.w) ? img.w : nearestPowerOfTwo(img.w);
            h = powerOfTwo(img.h) ? img.h : nearestPowerOfTwo(img.h);
        }
        out = Pic(w, h);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const uint8_t *px = img.pixel(x * img.w / w, y * img.h / h);
                out.at(x, y) = px[3] < 128 ? kTransparent : _palette.quantize({px[0], px[1], px[2]});
            }
        return true;
    };

    // NAME_1, NAME_2 and on, with no gap, are the frames of NAME when there are two at least; their files are
    // no textures of their own.
    std::map<std::string, std::vector<std::filesystem::path>> animations;
    for (const auto &[stem, file] : byStem) {
        const size_t bar = stem.rfind('_');
        if (bar == std::string::npos || bar == 0 || stem.substr(bar + 1) != "1")
            continue;
        const std::string name = stem.substr(0, bar);
        std::vector<std::filesystem::path> frames;
        for (int n = 1; n <= kMaxTextureFrames; ++n) {
            const auto it = byStem.find(name + "_" + std::to_string(n));
            if (it == byStem.end())
                break;
            frames.push_back(it->second);
        }
        if (frames.size() >= 2)
            animations[name] = std::move(frames);
    }
    std::set<std::filesystem::path> framed;
    for (const auto &[name, frames] : animations)
        framed.insert(frames.begin(), frames.end());

    const auto addPicture = [&](const std::string &name, std::vector<Pic> pics) {
        Texture t = make(name, pics);
        t.builtIn = false;
        const int w = pics[0].w;
        const int h = pics[0].h;
        add(std::move(t), h > 64 && w >= 512 ? TextureUse::kSky : TextureUse::kWall);
    };
    for (const auto &file : files) {
        const std::string stem = upper(file.stem().string());
        if (framed.count(file) || byStem[stem] != file)
            continue;
        Pic p(1, 1);
        if (read(file, 0, 0, p))
            addPicture(stem, {std::move(p)});
    }
    for (const auto &[name, frames] : animations) {
        std::vector<Pic> pics;
        for (const auto &file : frames) {
            Pic p(1, 1);
            // Every frame the first's size: the renderer masks by one width and height.
            if (read(file, pics.empty() ? 0 : pics[0].w, pics.empty() ? 0 : pics[0].h, p))
                pics.push_back(std::move(p));
        }
        if (!pics.empty())
            addPicture(name, std::move(pics));
    }
}

namespace {

constexpr std::array<const char *, kRamps> kRampNames = {"gray",  "brown", "tan",  "red",  "orange", "yellow",
                                                         "green", "olive", "teal", "blue", "navy",   "purple",
                                                         "pink",  "flesh", "rust", "glow"};

// One [NAME] of textures.ini, as read so far.
struct PaintSpec {
    std::string name;
    int line = 0;
    std::string paint;
    Ramp ramp = kGray;
    int second = -1; // a ramp, or the painter's own
    float shade = 8;
    int cellW = 0; // 0: the painter's own
    int cellH = 0;
    float rust = 0;
    uint32_t seed = 1;
    int size = 64;
    int frames = 1;
    int ticks = 0; // 0: as it is
    int use = -1;  // a TextureUse, or as it is
};

Pic painted(const PaintSpec &s, uint32_t seed) {
    Pic p(s.size, s.size);
    const auto second = [&](Ramp own) { return s.second < 0 ? own : Ramp(s.second); };
    const auto cell = [&](int w, int h) { return std::pair{s.cellW ? s.cellW : w, s.cellH ? s.cellH : h}; };
    if (s.paint == "bricks") {
        const auto [w, h] = cell(32, 16);
        bricks(p, s.ramp, w, h, second(kTan), s.shade, seed);
    } else if (s.paint == "blocks") {
        const auto [w, h] = cell(32, 32);
        blocks(p, s.ramp, w, h, s.shade, seed);
    } else if (s.paint == "plates") {
        const auto [w, h] = cell(32, 32);
        plates(p, s.ramp, w, h, s.shade, seed);
    } else if (s.paint == "tiles") {
        tilesOn(p, s.ramp, s.shade, cell(16, 16).first, second(kGray), 6, seed);
    } else if (s.paint == "carpet") {
        carpetOn(p, s.ramp, s.shade, seed);
    } else {
        noiseFill(p, s.ramp, s.shade, 4, float(cell(16, 16).first), seed);
    }
    if (s.rust > 0)
        rust(p, s.rust, seed + 1);
    return p;
}

} // namespace

void TextureSet::loadSettings(const std::filesystem::path &file, std::vector<std::string> &warnings) {
    std::ifstream in(file);
    if (!in)
        return;
    std::vector<PaintSpec> specs;
    std::string line;
    const auto warn = [&](int number, const std::string &what) {
        warnings.push_back(std::string(kTexturesFile) + " line " + std::to_string(number) + ": " + what);
    };
    for (int number = 1; std::getline(in, line); ++number) {
        const std::string t = text::trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';')
            continue;
        if (t.front() == '[') {
            if (t.back() != ']' || t.size() < 3) {
                warn(number, "not a [NAME]");
                specs.push_back({});
                continue;
            }
            PaintSpec spec;
            spec.name = upper(text::trim(t.substr(1, t.size() - 2)));
            spec.line = number;
            specs.push_back(spec);
            continue;
        }
        const size_t eq = t.find('=');
        if (specs.empty() || eq == std::string::npos) {
            warn(number, specs.empty() ? "before any [NAME]" : "not key=value");
            continue;
        }
        PaintSpec &s = specs.back();
        if (s.name.empty())
            continue;
        const std::string key = text::toLower(text::trim(t.substr(0, eq)));
        const std::string value = text::toLower(text::trim(t.substr(eq + 1)));
        const auto inRange = [&](float lo, float hi, float &out) {
            char *end = nullptr;
            const float v = std::strtof(value.c_str(), &end);
            if (value.empty() || *end != '\0' || !(v >= lo && v <= hi)) {
                warn(number, "[" + s.name + "] " + key + ": " + value + " isn't a number from " +
                                 std::to_string(int(lo)) + " to " + std::to_string(int(hi)));
                return false;
            }
            out = v;
            return true;
        };
        const auto whole = [&](int lo, int hi, int &out) {
            float v = 0;
            if (!inRange(float(lo), float(hi), v))
                return false;
            if (v != std::floor(v)) {
                warn(number, "[" + s.name + "] " + key + ": " + value + " isn't a whole number");
                return false;
            }
            out = int(v);
            return true;
        };
        const auto ramp = [&](int &out) {
            for (int r = 0; r < kGlow; ++r)
                if (value == kRampNames[size_t(r)]) {
                    out = r;
                    return;
                }
            warn(number, "[" + s.name + "] " + key + ": no ramp is named " + value);
        };
        if (key == "paint") {
            if (value == "bricks" || value == "blocks" || value == "noise" || value == "plates" || value == "tiles" ||
                value == "carpet")
                s.paint = value;
            else
                warn(number, "[" + s.name + "] paint: " + value +
                                 " isn't one of bricks, blocks, noise, plates, "
                                 "tiles or carpet");
        } else if (key == "ramp") {
            int r = s.ramp;
            ramp(r);
            s.ramp = Ramp(r);
        } else if (key == "second") {
            ramp(s.second);
        } else if (key == "shade") {
            inRange(0, 15, s.shade);
        } else if (key == "cell") {
            const size_t x = value.find('x');
            const std::string w = value.substr(0, x);
            const std::string h = x == std::string::npos ? w : value.substr(x + 1);
            char *ew = nullptr;
            char *eh = nullptr;
            const long cw = std::strtol(w.c_str(), &ew, 10);
            const long ch = std::strtol(h.c_str(), &eh, 10);
            if (w.empty() || h.empty() || *ew != '\0' || *eh != '\0' || cw < 4 || ch < 4 || cw > 1024 || ch > 1024)
                warn(number, "[" + s.name + "] cell: " + value + " isn't a width, or widthxheight, from 4 to 1024");
            else
                std::tie(s.cellW, s.cellH) = std::pair{int(cw), int(ch)};
        } else if (key == "rust") {
            inRange(0, 1, s.rust);
        } else if (key == "seed") {
            int seed = 0;
            if (whole(0, 1000000, seed))
                s.seed = uint32_t(seed);
        } else if (key == "size") {
            int size = 0;
            if (whole(16, 1024, size)) {
                if (powerOfTwo(size))
                    s.size = size;
                else
                    warn(number, "[" + s.name + "] size: " + value + " isn't a power of two");
            }
        } else if (key == "frames") {
            whole(1, kMaxTextureFrames, s.frames);
        } else if (key == "ticks") {
            whole(1, 600, s.ticks);
        } else if (key == "use") {
            if (value == "wall")
                s.use = int(TextureUse::kWall);
            else if (value == "flat")
                s.use = int(TextureUse::kFlat);
            else if (value == "sky")
                s.use = int(TextureUse::kSky);
            else
                warn(number, "[" + s.name + "] use: " + value + " isn't wall, flat or sky");
        } else {
            warn(number, "[" + s.name + "] no setting is named " + key);
        }
    }

    for (PaintSpec &s : specs) {
        if (s.name.empty())
            continue;
        if (s.paint.empty()) {
            const int at = find(s.name);
            if (at == kNone || at == _sky) {
                warn(s.line, "[" + s.name + "] no texture is named " + s.name + ", and it has no paint");
                continue;
            }
            if (s.ticks)
                _textures[size_t(at)].frameTicks = s.ticks;
            if (s.use >= 0)
                _uses[size_t(at)] = TextureUse(s.use);
            continue;
        }
        if (s.name == kSkyTexture) {
            warn(s.line, std::string("[") + kSkyTexture + "] marks the sky, and can't be painted");
            continue;
        }
        // A cell past the picture's side would leave no edge to draw: brought to it.
        s.cellW = std::min(s.cellW, s.size);
        s.cellH = std::min(s.cellH, s.size);
        std::vector<Pic> frames;
        for (int f = 0; f < s.frames; ++f)
            frames.push_back(painted(s, s.seed + uint32_t(f) * 101));
        Texture t = make(s.name, frames, s.ticks ? s.ticks : 8);
        t.builtIn = false;
        const int at = find(s.name);
        add(std::move(t), s.use >= 0 ? TextureUse(s.use) : TextureUse::kWall);
        if (at != kNone && s.use >= 0)
            _uses[size_t(at)] = TextureUse(s.use);
    }
}

int TextureSet::find(std::string_view name) const {
    const auto it = _byName.find(upper(name));
    return it == _byName.end() ? kNone : it->second;
}

int TextureSet::findOrAdd(std::string_view name) {
    if (name.empty() || name == "-")
        return kNone;
    const int found = find(name);
    if (found != kNone)
        return found;
    Texture t = make(upper(name), {missing()});
    t.missing = true;
    t.builtIn = false;
    add(std::move(t), TextureUse::kWall);
    return int(_textures.size()) - 1;
}

const std::string &TextureSet::name(int index) const {
    static const std::string kDash = "-";
    return index >= 0 && index < size() ? _textures[size_t(index)].name : kDash;
}

TextureUse TextureSet::use(int index) const {
    return index >= 0 && index < size() ? _uses[size_t(index)] : TextureUse::kWall;
}

} // namespace reluva::strata
