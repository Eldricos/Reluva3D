// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR's unit tests: looking round a panorama with the mouse.

#include "engines/phoenixvr/game/look.h"

#include "tests/support/test.h"

#include <cmath>

using namespace reluva::phoenixvr;

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDegree = kPi / 180;
constexpr int kWidth = 640;
constexpr int kHeight = 480;

bool near(float a, float b, float within = 1e-4f) {
    return std::abs(a - b) < within;
}

void testModes() {
    Look look;
    look.step(false, kWidth, kHeight);
    CHECK(look.mode() == PointerMode::kFollow);
    // A script's Cursor_Mode is for panoramas; stills are static.
    look.setDefaultMode(PointerMode::kBound);
    look.step(false, kWidth, kHeight);
    CHECK(look.mode() == PointerMode::kBound);
    look.step(true, kWidth, kHeight);
    CHECK(look.mode() == PointerMode::kStatic);
    look.step(false, kWidth, kHeight);
    CHECK(look.mode() == PointerMode::kBound);
    // Windows' cursor stays on a still.
    look.setDefaultMode(PointerMode::kSystem);
    look.step(false, kWidth, kHeight);
    look.step(true, kWidth, kHeight);
    CHECK(look.mode() == PointerMode::kSystem);
}

void testStatic() {
    Look look;
    look.setDefaultMode(PointerMode::kStatic);
    look.moveMouse(100, -40);
    look.step(false, kWidth, kHeight);
    // 0.005 a pixel; the view keeps still, the pointer looks right and up.
    CHECK(near(look.pointerX(), 0.5f) && near(look.pointerY(), -0.2f));
    CHECK(look.view().yaw == 0 && near(look.view().pitch, kPi / 2));
    CHECK(look.pointerYaw() > 0 && look.pointerYaw() < kPi / 2);
    CHECK(look.pointerPitch() > kPi / 2);
    // Ahead of the step, for drawing between steps: where the next step puts it, the pointer itself waiting.
    look.moveMouse(-100, 40);
    const auto [aheadX, aheadY] = look.pointerAhead();
    CHECK(near(aheadX, 0) && near(aheadY, 0) && near(look.pointerX(), 0.5f));
    look.step(false, kWidth, kHeight);
    CHECK(near(look.pointerX(), aheadX) && near(look.pointerY(), aheadY));
    look.moveMouse(-1000, 0);
    CHECK(look.pointerAhead().first == -1);
    look.step(false, kWidth, kHeight);
    // It stops at the view's edges.
    look.moveMouse(1000, 1000);
    look.step(false, kWidth, kHeight);
    CHECK(look.pointerX() == 1 && look.pointerY() == 1);
}

void testBound() {
    Look look;
    look.setDefaultMode(PointerMode::kBound);
    look.step(false, kWidth, kHeight);
    // Inside the edges, nothing turns.
    look.moveMouse(190, 0);
    look.step(false, kWidth, kHeight);
    CHECK(look.view().yaw == 0);
    // Pushed past the right edge, the view turns right, 4/16° the first
    // frame and faster after, as the original turned under emulation; the
    // pointer stays at the edge, so the view keeps turning.
    look.moveMouse(10, 0);
    look.step(false, kWidth, kHeight);
    CHECK(near(look.view().yaw, 0.004363f) && look.pointerX() == 1);
    look.step(false, kWidth, kHeight);
    look.step(false, kWidth, kHeight);
    CHECK(near(look.view().yaw, 0.024478f) && look.pointerX() == 1);
    // Moved in from the edge, it slows and stops.
    look.moveMouse(-10, 0);
    for (int i = 0; i < 100; ++i)
        look.step(false, kWidth, kHeight);
    const float stopped = look.view().yaw;
    look.step(false, kWidth, kHeight);
    CHECK(look.view().yaw == stopped && stopped > 0.024478f && near(look.pointerX(), 0.95f));
    // A count of the mouse is 1.6 pixels across and 1.2 down, the pointer put on the nearest.
    look.moveMouse(1, 1);
    look.step(false, kWidth, kHeight);
    CHECK(near(look.pointerX(), 0.95f + 2.0f / 320) && near(look.pointerY(), 1.0f / 240));
    // Pushed past the top, it looks up.
    look.moveMouse(-200, -300);
    look.step(false, kWidth, kHeight);
    CHECK(look.view().pitch > kPi / 2);
}

void testFollow() {
    Look look;
    // 16 pixels right is a degree this frame, coasting to over eight in all.
    look.moveMouse(16, 0);
    look.step(false, kWidth, kHeight);
    CHECK(near(look.view().yaw, kDegree));
    for (int i = 0; i < 100; ++i)
        look.step(false, kWidth, kHeight);
    CHECK(look.view().yaw > 8 * kDegree && look.view().yaw < 10 * kDegree);
    CHECK(near(look.pointerYaw(), look.view().yaw) && look.pointerX() == 0);
    // Cursor_Set_Speed halves it at 64.
    look.setView(ViewAngles{});
    look.setFollowSensitivity(64);
    look.moveMouse(32, 0);
    look.step(false, kWidth, kHeight);
    CHECK(near(look.view().yaw, kDegree));
    look.setFollowSensitivity(128);
    // Down looks down; left of yaw 0 comes round near 2π.
    look.setView(ViewAngles{});
    look.moveMouse(-16, 16);
    look.step(false, kWidth, kHeight);
    CHECK(look.view().yaw > 6.0f && look.view().pitch < kPi / 2);
    // Following, the pointer is the view's middle, the mouse turning the view: nothing to draw ahead.
    look.moveMouse(50, 0);
    CHECK((look.pointerAhead() == std::pair{look.pointerX(), look.pointerY()}));
}

void testClip() {
    Look look;
    look.setViewClip(360, 80);
    // The levels' Set_View_Clip(360,80): no lower than 10°, no higher than
    // 170°. (A turn of more than 10° in a frame wraps past the clip, as in the game.)
    const auto run = [&look](int dx, int dy) {
        for (int i = 0; i < 200; ++i) {
            look.moveMouse(dx, dy);
            look.step(false, kWidth, kHeight);
        }
    };
    run(0, 5);
    CHECK(near(look.view().pitch, 10 * kDegree));
    run(0, -5);
    CHECK(near(look.view().pitch, 170 * kDegree));
    // A yaw clip holds either side of 0.
    look.setView(ViewAngles{});
    look.setViewClip(30, 80);
    run(5, 0);
    CHECK(near(look.view().yaw, 30 * kDegree));
    run(-5, 0);
    CHECK(near(look.view().yaw, 2 * kPi - 30 * kDegree, 1e-3f));
}

void testKeys() {
    Look look;
    look.arrowKeys(false, true, true, false);
    CHECK(near(look.view().yaw, kDegree) && near(look.view().pitch, kPi / 2 + kDegree));
    // Zoom 5° a press, within 45° and 100°.
    look.zoom(true);
    CHECK(near(look.view().fov, 80 * kDegree));
    for (int i = 0; i < 20; ++i)
        look.zoom(true);
    CHECK(near(look.view().fov, 45 * kDegree));
    for (int i = 0; i < 20; ++i)
        look.zoom(false);
    CHECK(near(look.view().fov, 100 * kDegree));
}

void testPointAt() {
    Look look;
    look.step(false, kWidth, kHeight);
    // Following, the view turns to it, and stays there.
    CHECK(look.pointAt(1, 1.2f, kWidth, kHeight) && near(look.view().yaw, 1) && near(look.pointerPitch(), 1.2f));
    look.step(false, kWidth, kHeight);
    CHECK(near(look.view().yaw, 1) && near(look.pointerYaw(), 1));
    // On a still, the pointer goes to it, the view kept.
    look.step(true, kWidth, kHeight);
    CHECK(look.pointAt(1 + 10 * kDegree, kPi / 2, kWidth, kHeight) && near(look.view().yaw, 1));
    CHECK(look.pointerX() > 0 && near(look.pointerYaw(), 1 + 10 * kDegree, 1e-3f));
    // Out of sight, the view turns to it.
    CHECK(look.pointAt(4, kPi / 2, kWidth, kHeight) && near(look.view().yaw, 4) && near(look.pointerX(), 0, 1e-3f));
    // Windows' cursor isn't placed.
    look.setDefaultMode(PointerMode::kSystem);
    look.step(false, kWidth, kHeight);
    CHECK(!look.pointAt(1, 1, kWidth, kHeight));
}

} // namespace

static const reluva::test::Suite kSuite("phoenixvr.unit.look",
                                        {
                                            {"modes", [](const std::filesystem::path &) { testModes(); }},
                                            {"static", [](const std::filesystem::path &) { testStatic(); }},
                                            {"bound", [](const std::filesystem::path &) { testBound(); }},
                                            {"follow", [](const std::filesystem::path &) { testFollow(); }},
                                            {"clip", [](const std::filesystem::path &) { testClip(); }},
                                            {"keys", [](const std::filesystem::path &) { testKeys(); }},
                                            {"point at", [](const std::filesystem::path &) { testPointAt(); }},
                                        });
