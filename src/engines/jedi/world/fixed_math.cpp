// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/fixed_math.h"

#include "common/maths.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>

namespace reluva::jedi {

namespace {

// The original has these as tables. Each is made here the way that gives
// every one of its values, to the last bit: the half turns it was made
// with differ, as does the last digit of a pi typed in short.
constexpr double kCosineHalfTurn = 3.14159337;
constexpr double kTangentHalfTurn = 3.1415926535;

struct Tables {
    std::array<Fixed, kQuarterTurn + 1> cosines{};  // 0xecafc
    std::array<Fixed, 2 * kQuarterTurn> tangents{}; // 0xf0b00

    Tables() {
        constexpr double kHalfTurn = 2.0 * kQuarterTurn;
        for (size_t i = 0; i < cosines.size(); i++)
            cosines[i] = Fixed(maths::cos(double(i) * kCosineHalfTurn / kHalfTurn) * kOne);
        for (size_t i = 0; i < tangents.size(); i++) {
            if (i != kQuarterTurn) // where there's none
                tangents[i] = Fixed(maths::tan(double(i) * kTangentHalfTurn / kHalfTurn) * kOne);
        }
    }
};

const Tables &tables() {
    static const Tables kTables;
    return kTables;
}

} // namespace

// Digit by digit, with 8 more than are kept. What is left is held in 32
// bits, too few for the largest values, whose roots come out wrong as the
// game's do.
Fixed squareRoot(Fixed value) {
    uint32_t left = uint32_t(value);
    uint32_t root = 0;
    for (uint32_t bit = uint32_t(1) << 30; bit != 0; bit >>= 1) {
        if (left >= root + bit) {
            left -= root + bit;
            root += 2 * bit;
        }
        left <<= 1;
    }
    return Fixed(root >> 8);
}

Fixed distanceOf(Fixed dx, Fixed dz) {
    return squareRoot(add(multiply(dx / 2, dx / 2), multiply(dz / 2, dz / 2))) * 2;
}

Fixed roughDistance(Fixed dx, Fixed dz) {
    const auto [shorter, longer] = std::minmax({std::abs(dx), std::abs(dz)});
    return longer + shorter - shorter / 2;
}

Fixed cosine(int angle) {
    const int at = angle & (kFullTurn - 1);
    const auto &quarter = tables().cosines;
    if (at <= kQuarterTurn)
        return quarter[size_t(at)];
    if (at <= 2 * kQuarterTurn)
        return -quarter[size_t(2 * kQuarterTurn - at)];
    if (at <= 3 * kQuarterTurn)
        return -quarter[size_t(at - 2 * kQuarterTurn)];
    return quarter[size_t(kFullTurn - at)];
}

Fixed sine(int angle) {
    return cosine(angle - kQuarterTurn);
}

Fixed tangent(int angle) {
    return tables().tangents[size_t(angle & (2 * kQuarterTurn - 1))];
}

int arcsine(Fixed value) {
    const auto &quarter = tables().cosines;
    const Fixed size = std::abs(value);
    int i = 0;
    while (i < kQuarterTurn && size < quarter[size_t(i)])
        ++i;
    return kQuarterTurn - 1 - i + (value < 0 ? 2 * kQuarterTurn : 0);
}

int angleOf(Fixed dx, Fixed dz) {
    if (dx == 0 && dz == 0)
        return 0;
    // From the nearest axis, going evenly with the slope for want of an
    // arctangent; a quarter of a turn is 2 here.
    constexpr int kToAngle = 5;
    const bool alongZ = std::abs(int64_t(dz)) > std::abs(int64_t(dx));
    const Fixed axis = fromWhole(alongZ ? (dz < 0 ? 4 : 0) : (dx < 0 ? 6 : 2));
    const Fixed angle = alongZ ? axis + divide(dx, dz) : axis - divide(dz, dx);
    return (angle >> kToAngle) & (kFullTurn - 1);
}

Fixed dot(const Vector3 &a, const Vector3 &b) {
    return add(add(multiply(a.x, b.x), multiply(a.y, b.y)), multiply(a.z, b.z));
}

Vector3 normalized(const Vector3 &v) {
    const Fixed length = squareRoot(dot(v, v));
    if (length <= 0)
        return {};
    return {divide(v.x, length), divide(v.y, length), divide(v.z, length)};
}

Vector3 Matrix3::operator*(const Vector3 &v) const {
    return {dot({x.x, y.x, z.x}, v), dot({x.y, y.y, z.y}, v), dot({x.z, y.z, z.z}, v)};
}

Matrix3 Matrix3::operator*(const Matrix3 &first) const {
    return {*this * first.x, *this * first.y, *this * first.z};
}

Matrix3 rotation(int pitch, int yaw, int roll) {
    const Fixed sinPitch = sine(pitch);
    const Fixed cosPitch = cosine(pitch);
    const Fixed sinYaw = sine(yaw);
    const Fixed cosYaw = cosine(yaw);
    const Fixed sinRoll = sine(roll);
    const Fixed cosRoll = cosine(roll);
    const Fixed sinBoth = multiply(sinRoll, sinPitch);
    const Fixed cosBoth = multiply(cosRoll, sinPitch);
    Matrix3 m;
    m.x = {add(multiply(cosRoll, cosYaw), multiply(sinBoth, sinYaw)), multiply(cosPitch, sinRoll),
           add(multiply(-cosRoll, sinYaw), multiply(sinBoth, cosYaw))};
    m.y = {add(multiply(-sinRoll, cosYaw), multiply(cosBoth, sinYaw)), multiply(cosRoll, cosPitch),
           add(multiply(sinRoll, sinYaw), multiply(cosBoth, cosYaw))};
    m.z = {multiply(cosPitch, sinYaw), -sinPitch, multiply(cosPitch, cosYaw)};
    return m;
}

int turnBetween(int from, int to) {
    const int turn = (to & (kFullTurn - 1)) - (from & (kFullTurn - 1));
    if (std::abs(turn) < kFullTurn / 2)
        return turn;
    return turn < 0 ? turn + kFullTurn : turn - (kFullTurn - 1);
}

Heading headingOf(Fixed dx, Fixed dz) {
    const Fixed length = distanceOf(dx, dz);
    return {divide(dx, length), divide(dz, length), length};
}

Vector3 outward(const Vector3 &v) {
    const Heading level = headingOf(v.x, v.z);
    const Heading steep = headingOf(level.length, v.y);
    return {multiply(level.x, steep.x), steep.z, multiply(level.z, steep.x)};
}

Vector3 fromLook(const Vector3 &v, int pitch, int yaw) {
    const Fixed sinYaw = sine(-yaw);
    const Fixed cosYaw = cosine(-yaw);
    const Fixed sinPitch = sine(-pitch);
    const Fixed cosPitch = cosine(-pitch);
    const auto sum = [](Fixed a, Fixed b, Fixed c) { return add(add(a, b), c); };
    return {sum(multiply(v.x, cosYaw), multiply(v.y, multiply(sinYaw, sinPitch)),
                multiply(v.z, multiply(-sinYaw, cosPitch))),
            add(multiply(v.y, cosPitch), multiply(v.z, sinPitch)),
            sum(multiply(v.x, sinYaw), multiply(v.y, multiply(cosYaw, -sinPitch)),
                multiply(v.z, multiply(cosPitch, cosYaw)))};
}

} // namespace reluva::jedi
