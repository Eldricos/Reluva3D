// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/host/flight_stick.h"

#include "common/maths.h"

#include <algorithm>

namespace reluva::xwing {

namespace {

// How far the mouse moves, in its own units, to push the stick to its end.
constexpr float kMouseReach = 200;
// Left alone, the stick goes back to its centre as if by a spring: in each
// of these many seconds, all but 1/e of the way.
constexpr float kMouseReturn = 0.35f;
// Seconds an arrow key takes to push the stick to its end, and to let it back.
constexpr float kKeyReach = 0.4f;
constexpr float kKeyReturn = 0.15f;
constexpr float kTriggerPulled = 0.5f;

} // namespace

MouseFlight mouseFlight(const std::string &setting) {
    if (setting == "always")
        return MouseFlight::kAlways;
    if (setting == "never")
        return MouseFlight::kNever;
    return MouseFlight::kWithoutController;
}

x86::Joysticks::Device FlightStick::device() {
    x86::Joysticks::Device d;
    d.name = "Reluva Flight Stick";
    d.axes = 4; // X, Y, a throttle that's never moved, and the rudder
    d.buttons = 10;
    d.hat = true;
    return d;
}

void FlightStick::event(const Event &event, bool mouse) {
    switch (event.type) {
    case EventType::kMouseMove:
        if (mouse) {
            _x.mouse = std::clamp(_x.mouse + event.moveX / kMouseReach, -1.0f, 1.0f);
            _y.mouse = std::clamp(_y.mouse + event.moveY / kMouseReach, -1.0f, 1.0f);
        }
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const uint32_t bit = event.button == MouseButton::kLeft ? 1u : event.button == MouseButton::kRight ? 2u : 0u;
        // Let go whatever steers now: it may have been pressed before.
        if (event.type == EventType::kMouseUp)
            _buttons &= ~bit;
        else if (mouse)
            _buttons |= bit;
        break;
    }
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        const bool down = event.type == EventType::kKeyDown;
        if (event.key == key::kLeft)
            _x.less = down;
        else if (event.key == key::kRight)
            _x.more = down;
        else if (event.key == key::kUp)
            _y.less = down;
        else if (event.key == key::kDown)
            _y.more = down;
        break;
    }
    default:
        break;
    }
}

void FlightStick::release() {
    _x = _y = {};
    _buttons = 0;
}

x86::Joysticks::State FlightStick::sample(const GamepadState *controller, float seconds) {
    GamepadState pad;
    if (controller)
        pad = *controller;
    const float kept = maths::exp(-std::max(seconds, 0.0f) / kMouseReturn);
    int i = 0;
    for (Axis *axis : {&_x, &_y}) {
        const float target = float(axis->more) - float(axis->less);
        const float step = std::max(seconds, 0.0f) / (target != 0 ? kKeyReach : kKeyReturn);
        axis->keys += std::clamp(target - axis->keys, -step, step);
        pad.axes[i] = std::clamp(pad.axes[i] + axis->mouse + axis->keys, -1.0f, 1.0f);
        axis->mouse *= kept;
        ++i;
    }
    // The triggers pull the first two buttons, fire and roll as the game
    // sets them. They can't be the throttle, which the game sets as the axis
    // moves (0x432459): let go, they'd put it at half.
    const bool fire = pad.axes[5] > kTriggerPulled;
    const bool roll = pad.axes[4] > kTriggerPulled;
    pad.axes[4] = pad.axes[5] = 0;
    x86::Joysticks::State state = x86::Joysticks::stateOf(pad);
    state.buttons |= _buttons | (fire ? 1u : 0u) | (roll ? 2u : 0u);
    return state;
}

} // namespace reluva::xwing
