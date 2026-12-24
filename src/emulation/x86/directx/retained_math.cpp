// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained_math.h"

#include "common/maths.h"
#include "emulation/x86/cpu.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace reluva::x86::rm {

float asFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

uint32_t returnFloat(Cpu &c, float v) {
    c.fpuPush(double(v));
    return 0;
}

Matrix identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

Matrix multiply(const Matrix &a, const Matrix &b) {
    Matrix r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k)
                r[size_t(i * 4 + j)] += a[size_t(i * 4 + k)] * b[size_t(k * 4 + j)];
    return r;
}

// The inverse of an affine matrix (its last column 0, 0, 0, 1): the 3 x 3
// part's inverse, and the translation taken back through it.
Matrix inverse(const Matrix &m) {
    const float a = m[0];
    const float b = m[1];
    const float c = m[2];
    const float d = m[4];
    const float e = m[5];
    const float f = m[6];
    const float g = m[8];
    const float h = m[9];
    const float i = m[10];
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (det == 0)
        return identity();
    const float k = 1 / det;
    Matrix r = {(e * i - f * h) * k,
                (c * h - b * i) * k,
                (b * f - c * e) * k,
                0,
                (f * g - d * i) * k,
                (a * i - c * g) * k,
                (c * d - a * f) * k,
                0,
                (d * h - e * g) * k,
                (b * g - a * h) * k,
                (a * e - b * d) * k,
                0,
                0,
                0,
                0,
                1};
    for (int j = 0; j < 3; ++j)
        r[size_t(12 + j)] = -(m[12] * r[size_t(j)] + m[13] * r[size_t(4 + j)] + m[14] * r[size_t(8 + j)]);
    return r;
}

// The inverse of any invertible matrix (Gauss-Jordan, with partial
// pivoting): a projection's, which isn't affine.
Matrix inverseGeneral(const Matrix &m) {
    double a[4][8];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 8; ++j)
            a[i][j] = j < 4 ? m[size_t(i * 4 + j)] : (j - 4 == i ? 1 : 0);
    for (int col = 0; col < 4; ++col) {
        int pivot = col;
        for (int r = col + 1; r < 4; ++r)
            if (std::fabs(a[r][col]) > std::fabs(a[pivot][col]))
                pivot = r;
        if (std::fabs(a[pivot][col]) < 1e-12)
            return identity();
        std::swap(a[col], a[pivot]);
        const double k = a[col][col];
        for (double &v : a[col])
            v /= k;
        for (int r = 0; r < 4; ++r)
            if (r != col) {
                const double f = a[r][col];
                for (int j = 0; j < 8; ++j)
                    a[r][j] -= f * a[col][j];
            }
    }
    Matrix r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            r[size_t(i * 4 + j)] = float(a[i][j + 4]);
    return r;
}

Vector transformPoint(const Vector &p, const Matrix &m) {
    return {p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12], p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13],
            p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14]};
}

Vector transformDirection(const Vector &p, const Matrix &m) {
    return {p[0] * m[0] + p[1] * m[4] + p[2] * m[8], p[0] * m[1] + p[1] * m[5] + p[2] * m[9],
            p[0] * m[2] + p[1] * m[6] + p[2] * m[10]};
}

Vector normalized(const Vector &v) {
    const float n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return n > 0 ? Vector{v[0] / n, v[1] / n, v[2] / n} : v;
}

Vector cross(const Vector &a, const Vector &b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

Matrix rotation(Vector axis, float theta) {
    axis = normalized(axis);
    const float x = axis[0];
    const float y = axis[1];
    const float z = axis[2];
    const float c = maths::cos(theta);
    const float sn = maths::sin(theta);
    const float t = 1 - c;
    return {t * x * x + c,
            t * x * y + sn * z,
            t * x * z - sn * y,
            0,
            t * x * y - sn * z,
            t * y * y + c,
            t * y * z + sn * x,
            0,
            t * x * z + sn * y,
            t * y * z - sn * x,
            t * z * z + c,
            0,
            0,
            0,
            0,
            1};
}

Vector readVector(Cpu &c, uint32_t p) {
    return {asFloat(c.read32(p)), asFloat(c.read32(p + 4)), asFloat(c.read32(p + 8))};
}

void writeVector(Cpu &c, uint32_t p, const Vector &v) {
    if (c.valid(p, 12))
        for (uint32_t i = 0; i < 3; ++i)
            c.write32(p + 4 * i, bits(v[i]));
}

uint32_t colorRgb(float r, float g, float b, float a) {
    auto part = [](float f) { return uint32_t(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
    return part(a) << 24 | part(r) << 16 | part(g) << 8 | part(b);
}

Matrix basis(const Vector &front, const Vector &up) {
    const Vector z = normalized(front);
    const Vector x = normalized(cross(up, z));
    const Vector y = cross(z, x);
    return {x[0], x[1], x[2], 0, y[0], y[1], y[2], 0, z[0], z[1], z[2], 0, 0, 0, 0, 1};
}

float dot(const Vector &a, const Vector &b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

Quaternion quaternionOf(const Vector &axis, float theta) {
    const Vector v = normalized(axis);
    const float half = maths::sin(theta / 2);
    return {maths::cos(theta / 2), {v[0] * half, v[1] * half, v[2] * half}};
}

Quaternion quaternionOf(const Matrix &m) {
    // From whichever part is largest, as the others are found by dividing by it.
    const float trace = m[0] + m[5] + m[10];
    if (trace > 0) {
        const float s = std::sqrt(trace + 1) * 2;
        return {s / 4, {(m[6] - m[9]) / s, (m[8] - m[2]) / s, (m[1] - m[4]) / s}};
    }
    size_t i = 0;
    for (size_t k = 1; k < 3; ++k)
        if (m[k * 5] > m[i * 5])
            i = k;
    const size_t j = (i + 1) % 3;
    const size_t k = (i + 2) % 3;
    const float s = std::sqrt(std::max(0.0f, 1 + m[i * 5] - m[j * 5] - m[k * 5])) * 2;
    if (s == 0)
        return {};
    Quaternion q;
    q.s = (m[j * 4 + k] - m[k * 4 + j]) / s;
    q.v[i] = s / 4;
    q.v[j] = (m[i * 4 + j] + m[j * 4 + i]) / s;
    q.v[k] = (m[i * 4 + k] + m[k * 4 + i]) / s;
    return q;
}

Matrix matrixOf(const Quaternion &q) {
    const auto [x, y, z] = q.v;
    const float w = q.s;
    return {1 - 2 * (y * y + z * z),
            2 * (x * y + w * z),
            2 * (x * z - w * y),
            0,
            2 * (x * y - w * z),
            1 - 2 * (x * x + z * z),
            2 * (y * z + w * x),
            0,
            2 * (x * z + w * y),
            2 * (y * z - w * x),
            1 - 2 * (x * x + y * y),
            0,
            0,
            0,
            0,
            1};
}

Quaternion multiply(const Quaternion &a, const Quaternion &b) {
    const Vector side = cross(a.v, b.v);
    Quaternion q;
    q.s = a.s * b.s - dot(a.v, b.v);
    for (size_t k = 0; k < 3; ++k)
        q.v[k] = a.s * b.v[k] + b.s * a.v[k] + side[k];
    return q;
}

Quaternion slerp(const Quaternion &a, Quaternion b, float alpha) {
    float cosine = a.s * b.s + dot(a.v, b.v);
    if (cosine < 0) {
        cosine = -cosine;
        b.s = -b.s;
        for (float &f : b.v)
            f = -f;
    }
    float from = 1 - alpha;
    float to = alpha;
    if (cosine < 0.9999f) { // else so near that the straight way is the same
        const float angle = maths::acos(cosine);
        from = maths::sin(angle * from) / maths::sin(angle);
        to = maths::sin(angle * to) / maths::sin(angle);
    }
    Quaternion q;
    q.s = a.s * from + b.s * to;
    for (size_t k = 0; k < 3; ++k)
        q.v[k] = a.v[k] * from + b.v[k] * to;
    return q;
}

KeyWeights weighKeys(const std::vector<float> &times, float at, KeyBlend how, float period) {
    const auto count = int(times.size());
    if (period > 0) {
        at = times[0] + std::fmod(at - times[0], period);
        if (at < times[0])
            at += period;
    } else {
        at = std::clamp(at, times.front(), times.back());
    }
    // Between key i and the one after it, `t` of the way.
    const int i = std::max(0, int(std::upper_bound(times.begin(), times.end(), at) - times.begin()) - 1);
    const float next = i + 1 < count ? times[size_t(i) + 1] : times[0] + period;
    const float gap = next - times[size_t(i)];
    const float t = gap > 0 ? (at - times[size_t(i)]) / gap : 0;
    auto key = [&](int k) { return size_t(period > 0 ? (k + count) % count : std::clamp(k, 0, count - 1)); };
    KeyWeights w;
    w.key = {key(i - 1), key(i), key(i + 1), key(i + 2)};
    if (how == KeyBlend::kSpline) { // a uniform cubic B-spline's
        const float u = 1 - t;
        w.weight = {u * u * u / 6, (3 * t * t * t - 6 * t * t + 4) / 6, (3 * u * u * u - 6 * u * u + 4) / 6,
                    t * t * t / 6};
    } else {
        const float later = how == KeyBlend::kLinear ? t : t < 0.5f ? 0.0f : 1.0f;
        w.weight = {0, 1 - later, later, 0};
    }
    return w;
}

Quaternion readQuaternion(Cpu &c, uint32_t p) {
    return {asFloat(c.read32(p)), readVector(c, p + 4)};
}

void writeQuaternion(Cpu &c, uint32_t p, const Quaternion &q) {
    if (!c.valid(p, 16))
        return;
    c.write32(p, bits(q.s));
    writeVector(c, p + 4, q.v);
}

Matrix readMatrix(Cpu &c, uint32_t p) {
    Matrix m;
    for (uint32_t i = 0; i < 16; ++i)
        m[i] = asFloat(c.read32(p + 4 * i));
    return m;
}

void writeMatrix(Cpu &c, uint32_t p, const Matrix &m) {
    if (c.valid(p, 64))
        for (uint32_t i = 0; i < 16; ++i)
            c.write32(p + 4 * i, bits(m[i]));
}

} // namespace reluva::x86::rm
