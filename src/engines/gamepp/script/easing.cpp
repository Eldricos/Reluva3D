// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/script/easing.h"

#include <cmath>
#include <cstdlib>

namespace reluva::gamepp {

namespace {

/** From one angle to another the short way. */
int32_t shortWay(int32_t from, int32_t to) {
    return int16_t(uint16_t(to) - uint16_t(from));
}

/** Half of what's left, rounded away from zero. */
int32_t halfOf(int32_t left) {
    return (left + (left > 0 ? 1 : -1)) / 2;
}

} // namespace

float moveSmoothly(float from, float to, float step) {
    const float left = to - from;
    step = std::abs(step);
    if (step * 0.001f > std::abs(left))
        return to;
    if (std::abs(left * 0.5f) <= step)
        return left * 0.5f + from;
    return left > 0 ? from + step : from - step;
}

int32_t moveSmoothly(int32_t from, int32_t to, int32_t step) {
    if (from == to)
        return from;
    const int32_t half = halfOf(to - from);
    step = std::abs(step);
    if (step >= std::abs(half))
        return from + half;
    return to > from ? from + step : from - step;
}

int32_t turnSmoothly(int32_t from, int32_t to, int32_t step) {
    const int32_t left = shortWay(from, to);
    if (!left)
        return int16_t(to);
    const int32_t half = halfOf(left);
    step = std::abs(step);
    if (step >= std::abs(half))
        return int16_t(from + half);
    return int16_t(left > 0 ? from + step : from - step);
}

int32_t turnSteadily(int32_t from, int32_t to, int32_t step) {
    const int32_t left = shortWay(from, to);
    step = std::abs(step);
    if (step >= std::abs(left))
        return int16_t(to);
    return int16_t(left > 0 ? from + step : from - step);
}

} // namespace reluva::gamepp
