// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/maths.h"

#include <algorithm>
#include <cstdint>

namespace reluva::strata {

/** A point or a direction on the map, in map units (x east, y north). */
struct Vec2 {
    float x = 0;
    float y = 0;

    /** The usual arithmetic, component by component. */
    ///@{
    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2 &operator+=(Vec2 o) {
        x += o.x;
        y += o.y;
        return *this;
    }
    constexpr Vec2 &operator-=(Vec2 o) {
        x -= o.x;
        y -= o.y;
        return *this;
    }
    ///@}
    /** Equal when both coordinates are, exactly. */
    bool operator==(const Vec2 &) const = default;
};

/** The dot product, and the z of the cross product (positive when `b` is to the left of `a`). */
///@{
constexpr float dot(Vec2 a, Vec2 b) {
    return a.x * b.x + a.y * b.y;
}
constexpr float cross(Vec2 a, Vec2 b) {
    return a.x * b.y - a.y * b.x;
}
///@}

/** The length of `v`. */
inline float length(Vec2 v) {
    return float(maths::hypot(v.x, v.y));
}

/** `v` made a unit long; (0, 0) stays as it is. */
inline Vec2 normalized(Vec2 v) {
    const float l = length(v);
    return l > 0 ? v * (1 / l) : v;
}

/** The unit direction of an angle in radians, 0 east, counter-clockwise. */
inline Vec2 direction(float angle) {
    return {float(maths::cos(angle)), float(maths::sin(angle))};
}

/** The angle of a direction, -pi to pi. */
inline float angleOf(Vec2 v) {
    return float(maths::atan2(v.y, v.x));
}

/** The point of segment a-b nearest `p`, and how far along it that is (0 at a, 1 at b). */
inline Vec2 closestOnSegment(Vec2 p, Vec2 a, Vec2 b, float *along = nullptr) {
    const Vec2 ab = b - a;
    const float len2 = dot(ab, ab);
    float t = len2 > 0 ? dot(p - a, ab) / len2 : 0;
    t = std::clamp(t, 0.0f, 1.0f);
    if (along)
        *along = t;
    return a + ab * t;
}

/** The distance from `p` to segment a-b. */
inline float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    return length(p - closestOnSegment(p, a, b));
}

/**
 * Where the ray from `origin` along `dir` meets segment a-b: `t` along the
 * ray (in lengths of `dir`) and `u` along the segment (0 at a, 1 at b).
 * False when they're parallel or miss.
 */
inline bool raySegment(Vec2 origin, Vec2 dir, Vec2 a, Vec2 b, float &t, float &u) {
    const Vec2 ab = b - a;
    const float denom = cross(dir, ab);
    if (denom == 0)
        return false;
    const Vec2 ao = a - origin;
    t = cross(ao, ab) / denom;
    u = cross(ao, dir) / denom;
    return u >= 0 && u <= 1;
}

/** Whether segments a-b and c-d cross (touching at an end counts). */
inline bool segmentsCross(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    const float d1 = cross(b - a, c - a);
    const float d2 = cross(b - a, d - a);
    const float d3 = cross(d - c, a - c);
    const float d4 = cross(d - c, b - c);
    return ((d1 > 0) != (d2 > 0) || d1 == 0 || d2 == 0) && ((d3 > 0) != (d4 > 0) || d3 == 0 || d4 == 0) &&
           !(d1 == 0 && d2 == 0);
}

/** A rectangle on the map, min inside and max inside. */
struct Box {
    Vec2 min{1e30f, 1e30f};
    Vec2 max{-1e30f, -1e30f};

    /** Grows it to take in `p`. */
    void add(Vec2 p) {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
    }
    /** Whether `p` is inside it, or within `margin` of it. */
    bool contains(Vec2 p, float margin = 0) const {
        return p.x >= min.x - margin && p.x <= max.x + margin && p.y >= min.y - margin && p.y <= max.y + margin;
    }
    /** Whether it holds no point (nothing was added). */
    bool empty() const { return min.x > max.x; }
};

/** Pi, and the conversions between degrees and radians. */
///@{
constexpr float kPi = 3.14159265358979f;
constexpr float radians(float degrees) {
    return degrees * (kPi / 180);
}
constexpr float degrees(float radians) {
    return radians * (180 / kPi);
}
///@}

/** An angle brought into -pi to pi. */
inline float wrapAngle(float a) {
    while (a > kPi)
        a -= 2 * kPi;
    while (a < -kPi)
        a += 2 * kPi;
    return a;
}

} // namespace reluva::strata
