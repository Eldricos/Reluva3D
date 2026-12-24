// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/formats/geometry.h"

#include "common/maths.h"

namespace reluva::starfighter {

Matrix operator*(const Matrix &a, const Matrix &b) {
    Matrix out;
    for (size_t row = 0; row < 3; ++row)
        for (size_t col = 0; col < 3; ++col)
            out.m[row * 3 + col] =
                a.m[row * 3] * b.m[col] + a.m[row * 3 + 1] * b.m[3 + col] + a.m[row * 3 + 2] * b.m[6 + col];
    return out;
}

Vector operator*(const Matrix &a, const Vector &v) {
    return {a.m[0] * v.x + a.m[1] * v.y + a.m[2] * v.z, a.m[3] * v.x + a.m[4] * v.y + a.m[5] * v.z,
            a.m[6] * v.x + a.m[7] * v.y + a.m[8] * v.z};
}

Vector operator+(const Vector &a, const Vector &b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

Matrix turnAbout(const Vector &axis, float radians) {
    const float c = maths::cos(radians);
    const float s = maths::sin(radians);
    const float t = 1 - c;
    const auto [x, y, z] = axis;
    return {{t * x * x + c, t * x * y - s * z, t * x * z + s * y, t * x * y + s * z, t * y * y + c, t * y * z - s * x,
             t * x * z - s * y, t * y * z + s * x, t * z * z + c}};
}

Matrix turnOfAngles(const Vector &degrees) {
    constexpr float kRadians = 0.0174532925f;
    return turnAbout({0, 0, 1}, degrees.z * kRadians) * turnAbout({0, 1, 0}, degrees.y * kRadians) *
           turnAbout({1, 0, 0}, degrees.x * kRadians);
}

Matrix stretch(const Vector &scale) {
    return {{scale.x, 0, 0, 0, scale.y, 0, 0, 0, scale.z}};
}

Placement operator*(const Placement &parent, const Placement &child) {
    return {parent.turn * child.turn, parent * child.position};
}

Vector operator*(const Placement &p, const Vector &v) {
    return p.turn * v + p.position;
}

} // namespace reluva::starfighter
