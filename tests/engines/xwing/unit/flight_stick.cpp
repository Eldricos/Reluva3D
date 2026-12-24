// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's one joystick (src/engines/xwing/host/flight_stick.h), from the
// controller, the mouse and the arrow keys.

#include "engines/xwing/host/flight_stick.h"

#include "tests/support/test.h"

using namespace reluva;
using xwing::FlightStick;
using xwing::MouseFlight;

namespace {

constexpr uint16_t kCentre = x86::Joysticks::kCentre;

Event mouse(float x, float y) {
    Event e;
    e.type = EventType::kMouseMove;
    e.moveX = x;
    e.moveY = y;
    return e;
}

Event button(MouseButton which, bool down) {
    Event e;
    e.type = down ? EventType::kMouseDown : EventType::kMouseUp;
    e.button = which;
    return e;
}

Event keyEvent(uint32_t code, bool down) {
    Event e;
    e.type = down ? EventType::kKeyDown : EventType::kKeyUp;
    e.key = code;
    return e;
}

void testWhoSteers(const std::filesystem::path &) {
    CHECK(xwing::mouseFlight("") == MouseFlight::kWithoutController);
    CHECK(xwing::mouseFlight("always") == MouseFlight::kAlways && xwing::mouseFlight("never") == MouseFlight::kNever);
    CHECK(FlightStick().mouseSteers(false) && !FlightStick().mouseSteers(true));
    CHECK(FlightStick(MouseFlight::kAlways).mouseSteers(true) && !FlightStick(MouseFlight::kNever).mouseSteers(false));
}

// At rest, and with a controller: the throttle stays where it is whatever
// the triggers do, as moving it would set the ship's.
void testController(const std::filesystem::path &) {
    CHECK(FlightStick::device().axes == 4 && FlightStick::device().hat);
    FlightStick stick;
    x86::Joysticks::State s = stick.sample(nullptr, 1);
    CHECK(s.axes[0] == kCentre && s.axes[1] == kCentre && s.axes[2] == kCentre && s.axes[3] == kCentre);
    CHECK(s.buttons == 0 && s.pov == x86::Joysticks::kPovCentred);
    GamepadState pad;
    pad.axes[0] = 1;
    pad.axes[1] = -1;
    pad.axes[2] = 1;
    s = stick.sample(&pad, 0.01f);
    CHECK(s.axes[0] == 65535 && s.axes[1] == 0 && s.axes[2] == kCentre && s.axes[3] == 65535);
    pad.axes[5] = 1;
    s = stick.sample(&pad, 0.01f);
    CHECK(s.buttons == 1 && s.axes[2] == kCentre);
    pad.axes[4] = 1;
    pad.buttons = 1u << kPadWest;
    CHECK(stick.sample(&pad, 0.01f).buttons == 7);
}

void testMouse(const std::filesystem::path &) {
    FlightStick stick;
    stick.event(mouse(100, -5000), true);
    x86::Joysticks::State s = stick.sample(nullptr, 0.01f);
    CHECK(s.axes[0] > kCentre && s.axes[0] < 65535 && s.axes[1] == 0);
    // Left alone it goes back, all but there after two seconds.
    uint16_t before = s.axes[0];
    for (int i = 0; i < 20; ++i) {
        s = stick.sample(nullptr, 0.1f);
        CHECK(s.axes[0] <= before);
        before = s.axes[0];
    }
    CHECK(s.axes[0] - kCentre < 200);
    // Not steering, it does nothing; a button let go is let go all the same.
    stick.event(button(MouseButton::kLeft, true), true);
    stick.event(button(MouseButton::kRight, true), true);
    CHECK(stick.sample(nullptr, 0.01f).buttons == 3);
    stick.event(button(MouseButton::kLeft, false), false);
    CHECK(stick.sample(nullptr, 0.01f).buttons == 2);
    stick.release();
    stick.event(button(MouseButton::kLeft, true), false);
    stick.event(mouse(100, 100), false);
    s = stick.sample(nullptr, 0.01f);
    CHECK(s.buttons == 0 && s.axes[0] == kCentre && s.axes[1] == kCentre);
}

void testArrows(const std::filesystem::path &) {
    FlightStick stick;
    stick.event(keyEvent(key::kRight, true), false);
    stick.event(keyEvent(key::kUp, true), false);
    x86::Joysticks::State s = stick.sample(nullptr, 0.1f);
    CHECK(s.axes[0] > kCentre && s.axes[0] < 65535 && s.axes[1] < kCentre && s.axes[1] > 0);
    s = stick.sample(nullptr, 1);
    CHECK(s.axes[0] == 65535 && s.axes[1] == 0);
    // Both ways at once is neither; let go, it's back at the centre.
    stick.event(keyEvent(key::kLeft, true), false);
    CHECK(stick.sample(nullptr, 1).axes[0] == kCentre);
    stick.event(keyEvent(key::kRight, false), false);
    CHECK(stick.sample(nullptr, 1).axes[0] == 0);
    stick.event(keyEvent(key::kLeft, false), false);
    stick.event(keyEvent(key::kUp, false), false);
    s = stick.sample(nullptr, 1);
    CHECK(s.axes[0] == kCentre && s.axes[1] == kCentre);
}

} // namespace

static const reluva::test::Suite kSuite("xwing.unit.flight_stick", {
                                                                       {"who steers", testWhoSteers},
                                                                       {"controller", testController},
                                                                       {"mouse", testMouse},
                                                                       {"arrow keys", testArrows},
                                                                   });
