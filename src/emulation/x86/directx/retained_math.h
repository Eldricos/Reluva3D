// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::x86 {
class Cpu;
}

namespace reluva::x86::rm {

/** A 32-bit value's bits as a float, and a float's. */
///@{
float asFloat(uint32_t v);
uint32_t bits(float f);
///@}
/**
 * A D3DVALUE returned: on the x87 stack, where a 32-bit Windows program
 * takes a float a function returns (EAX means nothing then).
 */
uint32_t returnFloat(Cpu &c, float v);

/**
 * A D3DRMMATRIX4D: 4 rows of 4, for row vectors (a point is a row, times
 * the matrix), so the last row is the translation.
 */
using Matrix = std::array<float, 16>;
/** A D3DVECTOR. */
using Vector = std::array<float, 3>;

/** The identity matrix. */
Matrix identity();
/** `a` then `b`. */
Matrix multiply(const Matrix &a, const Matrix &b);
/** The inverse of an affine matrix (its last column 0, 0, 0, 1); the identity if it has none. */
Matrix inverse(const Matrix &m);
/** The inverse of any matrix, as a projection's, which isn't affine; the identity if it has none. */
Matrix inverseGeneral(const Matrix &m);
/** A rotation of `theta` radians about `axis`. */
Matrix rotation(Vector axis, float theta);
/** The axes of something facing along `front`, its up as near `up` as is square to it: x, y and z in the first rows. */
Matrix basis(const Vector &front, const Vector &up);
/** A point, and a direction (which a translation leaves), through an affine matrix. */
///@{
Vector transformPoint(const Vector &p, const Matrix &m);
Vector transformDirection(const Vector &p, const Matrix &m);
///@}
/** `v` made one unit long; itself if it has no length. */
Vector normalized(const Vector &v);
/** `a` × `b`, and `a` · `b`. */
///@{
Vector cross(const Vector &a, const Vector &b);
float dot(const Vector &a, const Vector &b);
///@}

/** A D3DRMQUATERNION: a rotation, the cosine of half its angle and its axis by the sine of that. */
struct Quaternion {
    float s = 1;
    Vector v{};
};
/** The rotation of `theta` radians about `axis`, and that of a matrix without scale. */
///@{
Quaternion quaternionOf(const Vector &axis, float theta);
Quaternion quaternionOf(const Matrix &m);
///@}
/** `q`'s rotation. */
Matrix matrixOf(const Quaternion &q);
/** The product `a` `b`. */
Quaternion multiply(const Quaternion &a, const Quaternion &b);
/** From `a` (0) to `b` (1) the shorter way round, at an even rate. */
Quaternion slerp(const Quaternion &a, Quaternion b, float alpha);

/** How values are found between keys. */
enum class KeyBlend { kNearest, kLinear, kSpline };
/** The keys a time falls among, four at most, and how much of each there is of it. */
struct KeyWeights {
    std::array<size_t, 4> key{};
    std::array<float, 4> weight{};
};
/**
 * The keys to blend at `at`.
 * @param times The keys' times, at least one, in order.
 * @param period With 0, the first and last keys hold beyond their times.
 *        Else the keys come round again each `period`, which has to reach
 *        past the last from the first.
 */
KeyWeights weighKeys(const std::vector<float> &times, float at, KeyBlend how, float period);

/** A D3DVECTOR in the process's memory. */
///@{
Vector readVector(Cpu &c, uint32_t p);
void writeVector(Cpu &c, uint32_t p, const Vector &v);
///@}
/** A D3DRMQUATERNION there, and a D3DRMMATRIX4D. */
///@{
Quaternion readQuaternion(Cpu &c, uint32_t p);
void writeQuaternion(Cpu &c, uint32_t p, const Quaternion &q);
Matrix readMatrix(Cpu &c, uint32_t p);
void writeMatrix(Cpu &c, uint32_t p, const Matrix &m);
///@}

/** A D3DCOLOR from parts 0 to 1, as D3DRMCreateColorRGB makes it. */
uint32_t colorRgb(float r, float g, float b, float a = 1);

} // namespace reluva::x86::rm
