// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A sound placed for headphones by Brown and Duda's head model
// (audio::Binaural): the ears' delays and the head's shadow at the paper's
// angles, the far ear later and duller, the same ahead, a sound moved
// across without a click, and DirectSound 3D's side and gain for it.
//
//   reluva-tests common.unit.binaural

#include "audio/binaural.h"
#include "common/maths.h"
#include "emulation/x86/directx/sound3d.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;
constexpr double kRadius = audio::kHeadRadius / 343; // seconds

bool near(double a, double b, double within = 1e-9) {
    return std::fabs(a - b) <= within;
}

// Facing the ear, beside the head, and behind it; the zero at its lowest
// 150 degrees round.
void testEarPath() {
    audio::EarPath p = audio::earPath(0);
    CHECK(near(p.delay, 0) && near(p.alpha, 2));
    p = audio::earPath(kPi / 2);
    CHECK(near(p.delay, kRadius));
    CHECK(near(p.alpha, 1.05 + 0.95 * maths::cos(kPi * 90 / 150)));
    p = audio::earPath(kPi);
    CHECK(near(p.delay, kRadius * (1 + kPi / 2)));
    CHECK(near(audio::earPath(kPi * 150 / 180).alpha, 0.1));
    // Past either end, as at it.
    CHECK(near(audio::earPath(-1).delay, 0) && near(audio::earPath(4).delay, p.delay));
}

// Each ear's output for a sine of `hz`, once settled: its level, as a
// share of the input's.
struct Levels {
    double left = 0;
    double right = 0;
};
Levels levels(double side, double hz) {
    audio::Binaural head(kRate);
    head.place(side);
    head.reset();
    Levels out;
    for (int i = 0; i < kRate / 2; ++i) {
        double l = 0;
        double r = 0;
        head.run(maths::sin(2 * kPi * hz * i / kRate), l, r);
        if (i > kRate / 4) {
            out.left = std::max(out.left, std::fabs(l));
            out.right = std::max(out.right, std::fabs(r));
        }
    }
    return out;
}

// From the right: the left ear's click that much later; high sounds duller
// there and brighter at the right, as the filter's alpha says; low ones the
// same at both. Ahead, the two alike.
void testSides() {
    audio::Binaural head(kRate);
    head.place(1);
    head.reset();
    int leftAt = -1;
    int rightAt = -1;
    for (int i = 0; i < 100; ++i) {
        double l = 0;
        double r = 0;
        head.run(i == 0 ? 1 : 0, l, r);
        if (leftAt < 0 && std::fabs(l) > 0.1)
            leftAt = i;
        if (rightAt < 0 && std::fabs(r) > 0.1)
            rightAt = i;
    }
    const double apart = kRadius * (1 + kPi / 2) * kRate; // about 29 samples
    CHECK(rightAt == 0 && std::abs(leftAt - int(std::lround(apart))) <= 1);

    const Levels high = levels(1, 12000);
    CHECK(near(high.right, 2, 0.1) && near(high.left, audio::earPath(kPi).alpha, 0.05));
    const Levels low = levels(1, 50);
    CHECK(near(low.left, 1, 0.05) && near(low.right, 1, 0.05));
    const Levels ahead = levels(0, 3000);
    CHECK(near(ahead.left, ahead.right, 1e-6));
    const Levels left = levels(-1, 12000);
    CHECK(near(left.left, high.right, 1e-6) && near(left.right, high.left, 1e-6));
}

// A low sine swung from the left to the right each tenth of a second: no
// step between samples far past the sine's own.
void testMoving() {
    audio::Binaural head(kRate);
    const double hz = 200;
    const double ownStep = 2 * kPi * hz / kRate;
    double last[2] = {0, 0};
    double most = 0;
    for (int i = 0; i < kRate; ++i) {
        if (i % (kRate / 10) == 0)
            head.place(i / (kRate / 10) % 2 ? 1 : -1);
        double out[2];
        head.run(maths::sin(2 * kPi * hz * i / kRate), out[0], out[1]);
        if (i > 0)
            for (int e = 0; e < 2; ++e)
                most = std::max(most, std::fabs(out[e] - last[e]));
        last[0] = out[0];
        last[1] = out[1];
    }
    CHECK(most < 3 * ownStep);
}

// DirectSound 3D's model gives where a source is across the head and its
// gain before the speakers' pan.
void testSound3d() {
    x86::Ds3dListener listener;
    x86::Ds3dSource s;
    s.position[0] = 1;
    x86::Ds3dResult r = x86::spatialize(listener, s);
    CHECK(near(r.side, 1) && near(r.both, r.right) && r.left < r.both);
    s.position[0] = -2;
    r = x86::spatialize(listener, s);
    CHECK(near(r.side, -1) && near(r.both, 0.5) && near(r.left, 0.5));
    s.position[0] = 0;
    s.position[2] = 1;
    CHECK(near(x86::spatialize(listener, s).side, 0));
}

const test::Suite kSuite("common.unit.binaural", {
                                                     {"ear path", [](const std::filesystem::path &) { testEarPath(); }},
                                                     {"sides", [](const std::filesystem::path &) { testSides(); }},
                                                     {"moving", [](const std::filesystem::path &) { testMoving(); }},
                                                     {"sound 3d", [](const std::filesystem::path &) { testSound3d(); }},
                                                 });

} // namespace
