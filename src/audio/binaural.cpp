// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/binaural.h"

#include "common/maths.h"

#include <algorithm>
#include <cmath>

namespace reluva::audio {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kSpeedOfSound = 343; // m/s, as the paper takes it
// The paper's choice for equation 5: the zero at its lowest 150 degrees from the ear.
constexpr double kAlphaMin = 0.1;
constexpr double kThetaMin = 150 * kPi / 180;
// How fast an ear's delay may change, in samples each sample: a sound
// swung across the head is carried round in about 30 ms, with a pitch
// bend of at most 2%.
constexpr double kSlew = 0.02;

} // namespace

EarPath earPath(double theta) {
    theta = std::clamp(theta, 0.0, kPi);
    const double radius = kHeadRadius / kSpeedOfSound;
    EarPath p;
    // Equation 2, then a radius's time later, so that facing the ear is 0.
    p.delay = radius + (theta < kPi / 2 ? -radius * maths::cos(theta) : radius * (theta - kPi / 2));
    // Equation 5.
    p.alpha = (1 + kAlphaMin / 2) + (1 - kAlphaMin / 2) * maths::cos(theta / kThetaMin * kPi);
    return p;
}

Binaural::Binaural(int rate) : _rate(std::max(rate, 1)) {
    // The pole at twice w0 = c / a (equation 4), by the bilinear transform
    // without prewarping: at 1.2 kHz, prewarping would move it under 0.1%.
    const double w0 = kSpeedOfSound / kHeadRadius;
    _k = double(_rate) / w0;
    _a1 = (1 - _k) / (1 + _k);
    // The longest delay, a half turn round the head, and the two samples interpolated between.
    const double longest = earPath(kPi).delay * double(_rate);
    _line.assign(size_t(std::ceil(longest)) + 3, 0);
    place(0);
    reset();
}

void Binaural::Ear::aim(const EarPath &path, int rate, double k) {
    target = path.delay * double(rate);
    // Equation 3 through the bilinear transform: its zero's coefficients
    // over the pole's 1 + k. At 0 Hz the gain is 1 whatever alpha is.
    b0 = (1 + path.alpha * k) / (1 + k);
    b1 = (1 - path.alpha * k) / (1 + k);
}

void Binaural::place(double side) {
    side = std::clamp(side, -1.0, 1.0);
    // Each ear on the axis through the head; the angle from it.
    _right.aim(earPath(maths::acos(side)), _rate, _k);
    _left.aim(earPath(maths::acos(-side)), _rate, _k);
}

void Binaural::run(double in, double &left, double &right) {
    _at = (_at + 1) % _line.size();
    _line[_at] = in;
    auto ear = [&](Ear &e) {
        e.delay += std::clamp(e.target - e.delay, -kSlew, kSlew);
        const double whole = std::floor(e.delay);
        const double part = e.delay - whole;
        const size_t n = _line.size();
        const auto back = size_t(whole);
        const double a = _line[(_at + n - back) % n];
        const double b = _line[(_at + n - back - 1) % n];
        const double x = a + (b - a) * part;
        const double y = e.b0 * x + e.b1 * e.x1 - _a1 * e.y1;
        e.x1 = x;
        e.y1 = y;
        return y;
    };
    left = ear(_left);
    right = ear(_right);
}

void Binaural::reset() {
    std::fill(_line.begin(), _line.end(), 0.0);
    _at = 0;
    for (Ear *e : {&_left, &_right}) {
        e->delay = e->target;
        e->x1 = 0;
        e->y1 = 0;
    }
}

} // namespace reluva::audio
