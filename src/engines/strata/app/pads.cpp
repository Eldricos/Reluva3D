// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/strata/app/pads.h"

#include <algorithm>
#include <cmath>

namespace reluva::strata {

namespace {

// A stick's middle, read as still: worn sticks rest a little off it.
constexpr float kDeadZone = 0.2f;

float stick(float v) {
    if (std::fabs(v) < kDeadZone)
        return 0;
    // From the dead zone's edge, so it starts slow rather than with a jump.
    const float out = (std::fabs(v) - kDeadZone) / (1 - kDeadZone);
    return std::clamp(v < 0 ? -out : out, -1.0f, 1.0f);
}

bool down(uint32_t buttons, GamepadButton b) {
    return (buttons >> b) & 1u;
}

} // namespace

TickInput padInput(const GamepadState &pad, uint32_t &held, bool alwaysRun) {
    TickInput in;
    const auto pressed = [&](GamepadButton b) { return down(pad.buttons, b) && !down(held, b); };
    in.run = alwaysRun != (pad.axes[4] > 0.5f);
    // The sticks' +Y is down: pushed up is forward.
    in.forward = -stick(pad.axes[1]);
    in.strafe = stick(pad.axes[0]);
    // Radians and heights of the picture a tick, as the keys turn and look.
    in.turn = -stick(pad.axes[2]) * (in.run ? 0.06f : 0.04f);
    in.look = -stick(pad.axes[3]) * 0.012f;
    in.fire = pad.axes[5] > 0.5f;
    in.use = down(pad.buttons, kPadWest);
    in.jump = down(pad.buttons, kPadSouth);
    in.crouch = down(pad.buttons, kPadEast);
    in.centre = pressed(kPadRightStick);
    if (pressed(kPadRightShoulder))
        in.cycle = 1;
    else if (pressed(kPadLeftShoulder))
        in.cycle = -1;
    in.useItem = pressed(kPadNorth);
    if (pressed(kPadRight))
        in.itemCycle = 1;
    else if (pressed(kPadLeft))
        in.itemCycle = -1;
    held = pad.buttons;
    return in;
}

bool padStart(const GamepadState &pad, uint32_t held) {
    return down(pad.buttons, kPadStart) && !down(held, kPadStart);
}

} // namespace reluva::strata
