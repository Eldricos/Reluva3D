// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/formats/text.h"

#include <cstdint>

namespace reluva::jedi {

/** 1 as a Fixed number, and half of it. */
///@{
constexpr Fixed kOne = 0x10000;
constexpr Fixed kHalf = 0x8000;
///@}

/** A whole number as a Fixed one; what doesn't fit is lost, as in the game. */
constexpr Fixed fromWhole(int value) {
    return Fixed(uint32_t(value) << 16);
}

/** The nearest whole number, halves up. */
constexpr int toWhole(Fixed value) {
    return Fixed(uint32_t(value) + uint32_t(kHalf)) >> 16;
}

/** Sums that wrap round, as the processor's do: a level's far corners can take them past the end. */
///@{
constexpr Fixed add(Fixed a, Fixed b) {
    return Fixed(uint32_t(a) + uint32_t(b));
}
constexpr Fixed subtract(Fixed a, Fixed b) {
    return Fixed(uint32_t(a) - uint32_t(b));
}
///@}

/** The product, what is past 16 bits of fraction dropped downwards. */
constexpr Fixed multiply(Fixed a, Fixed b) {
    return Fixed((int64_t(a) * b) >> 16);
}

/**
 * The quotient, dropped towards 0; 0 for a division by 0. The processor can't
 * do one whose result is too large, which the game gets past with the
 * dividend's low half.
 */
constexpr Fixed divide(Fixed a, Fixed b) {
    if (b == 0)
        return 0;
    const int64_t dividend = int64_t(uint64_t(int64_t(a)) << 16);
    const int64_t quotient = dividend / b;
    return quotient == Fixed(quotient) ? Fixed(quotient) : Fixed(uint32_t(dividend));
}

/** The square root, dropped downwards, as the game works it out in 32 bits: of a negative number it's of no use (0x8a0a4). */
Fixed squareRoot(Fixed value);

/** How long (dx, dz) is; halved first, so that a long one's square fits (0x579bc). */
Fixed distanceOf(Fixed dx, Fixed dz);

/** About how long (dx, dz) is, at most an eighth out: the longer and half the shorter (0x8a192). */
Fixed roughDistance(Fixed dx, Fixed dz);

/** A quarter of a turn, and a whole one, in the game's angles. */
///@{
constexpr int kQuarterTurn = 0x1000;
constexpr int kFullTurn = 0x4000;
///@}

/** Of an angle of any size, by the game's tables (0x89ef0, 0x89f91). */
///@{
Fixed sine(int angle);
Fixed cosine(int angle);
/** Up to a quarter of a turn either way. */
Fixed tangent(int angle);
///@}

/** The angle, up to a quarter of a turn, with that sine; half a turn more for one below 0 (0x8a002). */
int arcsine(Fixed value);

/** Which way (dx, dz) is: 0 along z, a quarter of a turn along x (0x8a10a). */
int angleOf(Fixed dx, Fixed dz);

/** How far it is from one angle to another, the shorter way round (0x57978). Half a turn and more loses 1. */
int turnBetween(int from, int to);

/** Which way (dx, dz) is, as a direction 1 long, and how long it is (0x57d3c). */
struct Heading {
    Fixed x = 0;
    Fixed z = 0;
    Fixed length = 0;
};
Heading headingOf(Fixed dx, Fixed dz);

/** A place or a direction; y grows downwards. */
struct Vector3 {
    Fixed x = 0;
    Fixed y = 0;
    Fixed z = 0;

    Vector3 operator+(const Vector3 &o) const { return {add(x, o.x), add(y, o.y), add(z, o.z)}; }
    Vector3 operator-(const Vector3 &o) const { return {subtract(x, o.x), subtract(y, o.y), subtract(z, o.z)}; }
};

/** The sum of the products of their parts. */
Fixed dot(const Vector3 &a, const Vector3 &b);

/** Made 1 long, or 0 if it has no length (0x89e50). */
Vector3 normalized(const Vector3 &v);

/** Where a blast throws what is so far from it: 1 long, but for the rounding of doing it in two steps (0x4ba84). */
Vector3 outward(const Vector3 &v);

/** A turn: what each axis becomes. */
struct Matrix3 {
    Vector3 x{kOne, 0, 0};
    Vector3 y{0, kOne, 0};
    Vector3 z{0, 0, kOne};

    /** `v` turned. */
    Vector3 operator*(const Vector3 &v) const;
    /** Both turns, `first` before this one. */
    Matrix3 operator*(const Matrix3 &first) const;
};

/** Turned by these angles (0x89578). */
Matrix3 rotation(int pitch, int yaw, int roll);

/** From how one who looks that way has it, to the right, down and ahead, to the level's directions (0x896b8, 0x89868). */
Vector3 fromLook(const Vector3 &v, int pitch, int yaw);

} // namespace reluva::jedi
