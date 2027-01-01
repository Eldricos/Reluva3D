// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/script/angles.h"

#include "common/maths.h"

#include <cmath>

namespace reluva::gamepp {

namespace {

constexpr int kSines = 4096;
constexpr int kTangents = 2048;
constexpr double kPi = 3.141592; // to as many places as the tables were made with
constexpr int32_t kQuarter = 0x4000;
constexpr int32_t kHalf = 0x8000;

// 0x85b72c: a turn's sines as floats, to six places, and 0 past the end.
const std::array<float, kSines + 1> &sines() {
    static const std::array<float, kSines + 1> kTable = [] {
        std::array<float, kSines + 1> t;
        for (int i = 0; i <= kSines; ++i)
            t[size_t(i)] = float(std::round(double(float(maths::sin(i * 2 * kPi / kSines))) * 1e6) / 1e6);
        t.back() = 0;
        return t;
    }();
    return kTable;
}

// 0x860730: the angles whose tangents go from -1 to 1.
const std::array<int32_t, kTangents + 2> &tangents() {
    static const std::array<int32_t, kTangents + 2> kTable = [] {
        std::array<int32_t, kTangents + 2> t;
        for (int i = 0; i <= kTangents; ++i)
            t[size_t(i)] = int32_t(maths::atan(double(i) / (kTangents / 2) - 1) * kHalf / kPi);
        t.back() = t[kTangents];
        return t;
    }();
    return kTable;
}

int32_t angleOfTangent(float tangent) {
    const float at = (tangent + 1) * (kTangents / 2);
    if (!(at >= 0 && at <= kTangents))
        return 0;
    const size_t i = size_t(at);
    const float past = at - float(i);
    return int32_t(float(tangents()[i]) * (1 - past) + float(tangents()[i + 1]) * past);
}

} // namespace

float sineOf(int32_t angle) {
    const float past = float(angle & 15) * 0.0625f;
    const size_t i = size_t(angle >> 4 & (kSines - 1));
    return (1 - past) * sines()[i] + past * sines()[i + 1];
}

float cosineOf(int32_t angle) {
    return sineOf(int32_t(uint32_t(angle) + uint32_t(kQuarter)));
}

// By whichever of the two is the longer (0x649a60).
int32_t angleOf(float across, float along) {
    if (along > across)
        return along > -across ? angleOfTangent(across / along) : -kQuarter - angleOfTangent(along / across);
    if (along > -across)
        return kQuarter - angleOfTangent(along / across);
    return across == 0 && along == 0 ? 0 : angleOfTangent(across / along) - kHalf;
}

namespace {

std::array<float, 9> turnedBy(float sr, float cr, float sp, float cp, float sy, float cy) {
    return {sy * sr * sp + cy * cr,
            -(cp * sr),
            cy * sr * sp - sy * cr,
            cy * sr - sy * cr * sp,
            cp * cr,
            -(sy * sr) - cy * cr * sp,
            cp * sy,
            sp,
            cy * cp};
}

} // namespace

// 0x5fe7f0
std::array<float, 9> turned(int32_t roll, int32_t pitch, int32_t yaw) {
    return turnedBy(sineOf(roll), cosineOf(roll), sineOf(pitch), cosineOf(pitch), sineOf(yaw), cosineOf(yaw));
}

// 0x5fad50
std::array<float, 9> facing(const std::array<float, 3> &ahead, int32_t roll) {
    constexpr float kLeastAcross = 0.001f; // of the height, both squared
    const float across = ahead[0] * ahead[0] + ahead[2] * ahead[2];
    const float up = ahead[1] * ahead[1];
    if (across <= up * kLeastAcross)
        return turned(roll, -kQuarter, 0);
    const float length = std::sqrt(across + up);
    const float level = std::sqrt(across);
    return turnedBy(sineOf(roll), cosineOf(roll), ahead[1] / length, level / length, ahead[0] / level,
                    ahead[2] / level);
}

} // namespace reluva::gamepp
