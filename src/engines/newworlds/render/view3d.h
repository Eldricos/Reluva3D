// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/maths.h"
#include "engines/newworlds/render/rasterizer.h"

#include <algorithm>
#include <cmath>
#include <vector>

// Small 3D helpers shared by the viewers: vectors, an orbiting camera, and
// near-plane clipping. World space is right-handed with z up.

namespace reluva::newworlds {

struct Vec {
    float x;
    float y;
    float z;
};
inline Vec operator+(Vec a, Vec b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Vec operator-(Vec a, Vec b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Vec operator*(Vec a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(Vec a, Vec b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec cross(Vec a, Vec b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Vec normalize(Vec a) {
    const float len = std::sqrt(dot(a, a));
    return len > 0 ? a * (1.0f / len) : Vec{0, 0, 0};
}

// A polygon corner in view space (x right, y up, z away from the camera).
struct ViewVertex {
    float x;
    float y;
    float z;
    float u;
    float v;
    float s = 1; // light level
    // environment-map coordinates
    float eu = 0;
    float ev = 0;
    float t = 0; // a tint's share
};

// A camera looking at `centre` from `distance` away, turned by yaw about z and
// raised by pitch (and rolled by roll about its view, its up turned towards
// its right), with a perspective projection onto a w x h screen.
struct OrbitCamera {
    Vec eye;
    Vec right;
    Vec up;
    Vec forward;
    float focal;
    float nearZ;
    float halfW;
    float halfH;

    OrbitCamera(Vec centre, float yaw, float pitch, float distance, int w, int h, float roll = 0)
        // (The focal: 0.8 of the view's width, as STNW.exe's display
        // surfaces set it, 0x616480, at the zoom the game starts at: 64
        // degrees across.)
        : focal(float(w) * 0.8f), nearZ(distance * 0.01f), halfW(float(w) / 2), halfH(float(h) / 2) {
        const Vec toCamera{maths::cos(pitch) * maths::sin(yaw), -maths::cos(pitch) * maths::cos(yaw),
                           maths::sin(pitch)};
        eye = centre + toCamera * distance;
        forward = toCamera * -1.0f;
        right = normalize(cross(forward, Vec{0, 0, 1}));
        up = cross(right, forward);
        if (roll != 0) {
            const float c = maths::cos(roll);
            const float s = maths::sin(roll);
            const Vec r = right * c - up * s;
            const Vec u = right * s + up * c;
            right = r, up = u;
        }
    }
    ViewVertex toView(Vec p, float u = 0, float v = 0) const {
        const Vec d = p - eye;
        return {dot(d, right), dot(d, up), dot(d, forward), u, v};
    }
    Vec directionToView(Vec n) const { return {dot(n, right), dot(n, up), dot(n, forward)}; }
    ScreenVertex project(const ViewVertex &p) const {
        return {halfW + focal * p.x / p.z, halfH - focal * p.y / p.z, 1.0f / p.z, p.u, p.v, p.s, p.eu, p.ev, p.t};
    }
};

// Keep the part of the polygon with z >= nearZ (Sutherland-Hodgman).
inline std::vector<ViewVertex> clipNear(const std::vector<ViewVertex> &in, float nearZ) {
    if (std::all_of(in.begin(), in.end(), [&](const ViewVertex &v) { return v.z >= nearZ; }))
        return in; // (the usual case: nothing to cut)
    std::vector<ViewVertex> out;
    for (size_t i = 0; i < in.size(); ++i) {
        const ViewVertex &a = in[i];
        const ViewVertex &b = in[(i + 1) % in.size()];
        const bool aIn = a.z >= nearZ;
        const bool bIn = b.z >= nearZ;
        if (aIn)
            out.push_back(a);
        if (aIn != bIn) {
            const float t = (nearZ - a.z) / (b.z - a.z);
            out.push_back({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, nearZ, a.u + (b.u - a.u) * t,
                           a.v + (b.v - a.v) * t, a.s + (b.s - a.s) * t, a.eu + (b.eu - a.eu) * t,
                           a.ev + (b.ev - a.ev) * t, a.t + (b.t - a.t) * t});
        }
    }
    return out;
}

// The same in place, without a copy when nothing is cut.
inline void clipNearInPlace(std::vector<ViewVertex> &poly, float nearZ) {
    if (!std::all_of(poly.begin(), poly.end(), [&](const ViewVertex &v) { return v.z >= nearZ; }))
        poly = clipNear(poly, nearZ);
}

} // namespace reluva::newworlds
