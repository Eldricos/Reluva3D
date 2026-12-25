// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "graphics/gfx3d.h"

#include <cmath>

namespace reluva::zero {

inline gfx::Vec3 plus(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}

inline gfx::Vec3 minus(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

inline gfx::Vec3 times(const gfx::Vec3 &a, float by) {
    return {a[0] * by, a[1] * by, a[2] * by};
}

/** `a` and `by` times `b`. */
inline gfx::Vec3 along(const gfx::Vec3 &a, const gfx::Vec3 &b, float by) {
    return {a[0] + b[0] * by, a[1] + b[1] * by, a[2] + b[2] * by};
}

inline float dot(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline gfx::Vec3 cross(const gfx::Vec3 &a, const gfx::Vec3 &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

inline float length(const gfx::Vec3 &a) {
    return std::sqrt(dot(a, a));
}

/** `a` made as long as 1, or `otherwise` where it has no direction. */
inline gfx::Vec3 unit(const gfx::Vec3 &a, const gfx::Vec3 &otherwise = {0, 1, 0}) {
    const float size = length(a);
    return size > 1e-6f ? times(a, 1 / size) : otherwise;
}

/** A direction turned by a transform, without its move. */
inline gfx::Vec3 turned(const gfx::Mat4 &m, const gfx::Vec3 &v) {
    return {m[0] * v[0] + m[4] * v[1] + m[8] * v[2], m[1] * v[0] + m[5] * v[1] + m[9] * v[2],
            m[2] * v[0] + m[6] * v[1] + m[10] * v[2]};
}

/** Where a transform puts its origin. */
inline gfx::Vec3 originOf(const gfx::Mat4 &m) {
    return {m[12], m[13], m[14]};
}

/** One of a transform's axes: 0, 1 or 2. */
inline gfx::Vec3 axisOf(const gfx::Mat4 &m, size_t axis) {
    return {m[axis * 4], m[axis * 4 + 1], m[axis * 4 + 2]};
}

/** The transform with these axes and place. */
inline gfx::Mat4 frameOf(const gfx::Vec3 &x, const gfx::Vec3 &y, const gfx::Vec3 &z, const gfx::Vec3 &at) {
    return {x[0], x[1], x[2], 0, y[0], y[1], y[2], 0, z[0], z[1], z[2], 0, at[0], at[1], at[2], 1};
}

/** A place, turned no way. */
inline gfx::Mat4 translated(const gfx::Vec3 &at) {
    return frameOf({1, 0, 0}, {0, 1, 0}, {0, 0, 1}, at);
}

/** What undoes a transform that only turns and moves. */
inline gfx::Mat4 undone(const gfx::Mat4 &m) {
    const gfx::Vec3 at = originOf(m);
    return {m[0],
            m[4],
            m[8],
            0,
            m[1],
            m[5],
            m[9],
            0,
            m[2],
            m[6],
            m[10],
            0,
            -dot(axisOf(m, 0), at),
            -dot(axisOf(m, 1), at),
            -dot(axisOf(m, 2), at),
            1};
}

} // namespace reluva::zero
