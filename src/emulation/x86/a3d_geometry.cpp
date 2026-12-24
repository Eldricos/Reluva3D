// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/a3d_geometry.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace reluva::x86 {

namespace {

using Vector = A3dGeometry::Vector;
using Matrix = A3dGeometry::Matrix;

constexpr size_t kStackDepth = 32;
// Begin's types: the corners in the low bits, and a flag for subfaces.
constexpr uint32_t kSubface = 0x80000000u;
// The most reflections of a source heard: the nearest.
constexpr size_t kMostReflections = 16;

Vector minus(const Vector &a, const Vector &b) {
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
Vector along(const Vector &from, const Vector &way, double t) {
    return {from[0] + way[0] * t, from[1] + way[1] * t, from[2] + way[2] * t};
}
double dot(const Vector &a, const Vector &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
Vector cross(const Vector &a, const Vector &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
double length(const Vector &a) {
    return std::sqrt(dot(a, a));
}

// Where the line between two places meets a polygon's plane, as a part of
// the way; nothing unless it's truly between them.
std::optional<double> crossing(const A3dGeometry::Polygon &p, const Vector &from, const Vector &to) {
    constexpr double kEnd = 1e-6; // of the way: a source on a wall isn't behind it
    const Vector way = minus(to, from);
    const double speed = dot(p.normal, way);
    if (std::abs(speed) < 1e-12)
        return std::nullopt;
    const double t = dot(p.normal, minus(p.corners[0], from)) / speed;
    if (!(t > kEnd && t < 1 - kEnd))
        return std::nullopt;
    return t;
}

// As much more let through as an opening gives.
A3dGeometry::Passed opened(A3dGeometry::Passed p, double open) {
    p.gain += (1 - p.gain) * open;
    p.high += (1 - p.high) * open;
    // Without its high frequencies there's nothing left of a sound.
    if (p.high <= 0)
        p.gain = 0;
    return p;
}

} // namespace

Vector A3dGeometry::transformed(const Matrix &m, const Vector &v, bool direction) {
    Vector out{};
    for (size_t row = 0; row < 3; ++row)
        out[row] = double(m[row]) * v[0] + double(m[4 + row]) * v[1] + double(m[8 + row]) * v[2] +
                   (direction ? 0 : double(m[12 + row]));
    return out;
}

bool A3dGeometry::push() {
    if (_state.stack.size() >= kStackDepth)
        return false;
    _state.stack.push_back(_state.stack.back());
    return true;
}

bool A3dGeometry::pop() {
    if (_state.stack.size() <= 1)
        return false;
    _state.stack.pop_back();
    return true;
}

void A3dGeometry::multiply(const Matrix &m) {
    const Matrix a = matrix();
    Matrix out{};
    for (size_t column = 0; column < 4; ++column)
        for (size_t row = 0; row < 4; ++row)
            for (size_t i = 0; i < 4; ++i)
                out[4 * column + row] += a[4 * i + row] * m[4 * column + i];
    load(out);
}

void A3dGeometry::translate(const Vector &by) {
    multiply({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, float(by[0]), float(by[1]), float(by[2]), 1});
}

void A3dGeometry::scale(const Vector &by) {
    multiply({float(by[0]), 0, 0, 0, 0, float(by[1]), 0, 0, 0, 0, float(by[2]), 0, 0, 0, 0, 1});
}

void A3dGeometry::rotate(double degrees, const Vector &axis) {
    const double size = length(axis);
    if (size <= 0)
        return;
    const double angle = degrees * 3.14159265358979323846 / 180;
    const double c = maths::cos(angle);
    const double s = maths::sin(angle);
    const double x = axis[0] / size;
    const double y = axis[1] / size;
    const double z = axis[2] / size;
    const double k = 1 - c;
    multiply({float(x * x * k + c), float(y * x * k + z * s), float(z * x * k - y * s), 0, //
              float(x * y * k - z * s), float(y * y * k + c), float(z * y * k + x * s), 0, //
              float(x * z * k + y * s), float(y * z * k - x * s), float(z * z * k + c), 0, //
              0, 0, 0, 1});
}

void A3dGeometry::setTag(uint32_t tag) {
    _state.tag = tag;
    _state.tagged = true;
}

bool A3dGeometry::begin(uint32_t type) {
    const uint32_t corners = type & ~kSubface;
    if (corners != 3 && corners != 4)
        return false;
    _corners = corners;
    _subfaces = type & kSubface;
    _sent.clear();
    return true;
}

void A3dGeometry::end() {
    _corners = 0;
    _sent.clear();
}

void A3dGeometry::corner(const Vector &at) {
    if (!_corners)
        return;
    _sent.push_back(transformed(matrix(), at));
    if (_sent.size() < _corners)
        return;
    Polygon p;
    p.corners = std::move(_sent);
    _sent.clear();
    // The plane is the corners' own: the diagonals', which for a triangle are two of its sides.
    p.normal = cross(minus(p.corners[2], p.corners[0]), minus(p.corners.back(), p.corners[1]));
    const double size = length(p.normal);
    p.tagged = std::exchange(_state.tagged, false);
    if (!(size > 0) || (!_recorded && !_open))
        return;
    for (double &n : p.normal)
        n /= size;
    p.material = _state.material;
    p.uses = _state.uses;
    p.tag = _state.tag;
    p.subface = _subfaces;
    p.opening = _state.opening;
    (_recorded ? *_recorded : _polygons).push_back(std::move(p));
}

void A3dGeometry::clear() {
    _polygons.clear();
    _open = true;
}

void A3dGeometry::record(std::vector<Polygon> *into) {
    _before = _state;
    _recorded = into;
}

void A3dGeometry::stopRecording() {
    _state = _before;
    _recorded = nullptr;
}

void A3dGeometry::add(const std::vector<Polygon> &list) {
    if (_open)
        _polygons.insert(_polygons.end(), list.begin(), list.end());
}

// Whether a place on a polygon's plane is within its (convex) outline.
bool A3dGeometry::covers(const Polygon &p, const Vector &at) const {
    Vector place = at;
    if (bloat != 1 && bloat > 0) {
        Vector middle{};
        for (const Vector &c : p.corners)
            middle = along(middle, c, 1 / double(p.corners.size()));
        place = along(middle, minus(at, middle), 1 / bloat);
    }
    int side = 0;
    for (size_t i = 0; i < p.corners.size(); ++i) {
        const Vector edge = minus(p.corners[(i + 1) % p.corners.size()], p.corners[i]);
        const double s = dot(cross(edge, minus(place, p.corners[i])), p.normal);
        if (s == 0)
            continue;
        if (side && (s > 0) != (side > 0))
            return false;
        side = s > 0 ? 1 : -1;
    }
    return true;
}

// How far open a polygon is at a place on it: by the subfaces that lie on it there.
double A3dGeometry::openAt(const Polygon &p, const Vector &at) const {
    constexpr double kFlush = 1e-3; // of its size: how far off its plane a subface may be
    const double near = kFlush * length(minus(p.corners[2], p.corners[0]));
    double open = 0;
    for (const Polygon &sub : _polygons)
        if (sub.subface && sub.opening && std::abs(dot(sub.normal, p.normal)) > 1 - kFlush &&
            std::abs(dot(sub.normal, minus(at, sub.corners[0]))) <= near && covers(sub, at))
            open = std::max(open, std::clamp(sub.opening(), 0.0, 1.0));
    return open;
}

A3dGeometry::Occlusion A3dGeometry::between(const Vector &from, const Vector &to, const Polygon *except) const {
    Occlusion out;
    for (const Polygon &p : _polygons) {
        if (&p == except || p.subface || !(p.uses & kOcclusions))
            continue;
        const auto t = crossing(p, from, to);
        if (!t)
            continue;
        const Vector at = along(from, minus(to, from), *t);
        if (!covers(p, at))
            continue;
        const double open = openAt(p, at);
        const Passed through = opened(p.material.transmitted, open);
        out.passed.gain *= through.gain;
        out.passed.high *= through.high;
        out.blocked = 1 - (1 - out.blocked) * open;
    }
    return out;
}

std::vector<A3dGeometry::Reflection> A3dGeometry::reflections(const Vector &from, const Vector &to,
                                                              bool occluded) const {
    std::vector<Reflection> out;
    for (const Polygon &p : _polygons) {
        // One without a tag can't be followed from frame to frame, so isn't reflected by.
        if (p.subface || !p.tagged || !(p.uses & kReflections))
            continue;
        const double source = dot(p.normal, minus(from, p.corners[0]));
        const double listener = dot(p.normal, minus(to, p.corners[0]));
        if (source * listener <= 0)
            continue;
        Reflection r;
        r.from = along(from, p.normal, -2 * source);
        const auto t = crossing(p, r.from, to);
        if (!t)
            continue;
        const Vector at = along(r.from, minus(to, r.from), *t);
        if (!covers(p, at))
            continue;
        r.tag = p.tag;
        r.passed = p.material.reflected;
        r.passed.gain = r.passed.high > 0 ? r.passed.gain * (1 - openAt(p, at)) : 0;
        if (occluded)
            for (const auto &leg : {between(from, at, &p), between(at, to, &p)}) {
                r.passed.gain *= leg.passed.gain;
                r.passed.high *= leg.passed.high;
            }
        if (r.passed.gain <= 0)
            continue;
        r.distance = length(minus(to, r.from));
        out.push_back(r);
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const Reflection &a, const Reflection &b) { return a.distance < b.distance; });
    if (out.size() > kMostReflections)
        out.resize(kMostReflections);
    return out;
}

} // namespace reluva::x86
