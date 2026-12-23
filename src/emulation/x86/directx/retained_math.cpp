// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/directx/retained_math.h"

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
    const float c = std::cos(theta);
    const float sn = std::sin(theta);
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

} // namespace reluva::x86::rm
