// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/joystick.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace reluva::jedi {

namespace {

constexpr uint32_t kClickTicks = 0x1d;
// A stick's way from the middle to its end is so many steps.
constexpr int kSteps = 16;

} // namespace

Fixed Joystick::curve(float place) {
    constexpr Fixed kCurve[kSteps + 1] = {0,     0,     0,     0,     0,     0,     6553,  13107, 19660,
                                          26214, 32768, 39321, 45875, 52428, 52428, 65536, 65536};
    const int step = int(std::floor(std::clamp(place, -1.0F, 1.0F) * kSteps));
    return step < 0 ? -kCurve[-step] : kCurve[step];
}

// 0x2c2d4
void Joystick::read(const GamepadState &pad, uint32_t clock) {
    constexpr GamepadButton kPadButtons[kButtons] = {kPadSouth, kPadEast, kPadWest, kPadNorth};
    const auto isHeld = [&pad](GamepadButton button) { return (pad.buttons >> button & 1) != 0; };
    _values[kAcross] = curve(pad.axes[0]);
    _values[kDownwards] = curve(pad.axes[1]);
    for (size_t i = 0; i < kButtons; ++i) {
        const Fixed held = isHeld(kPadButtons[i]) ? kOne : 0;
        Fixed &click = _values[kClick + i];
        Fixed &twice = _values[kDouble + i];
        // While the second press is held, it goes on being one.
        if ((click != 0 && held == 0) || twice != 0)
            _letGo[i] = clock;
        const uint32_t since = clock - _letGo[i];
        _values[kButton + i] = held;
        click = since > kClickTicks ? held : 0;
        twice = since < kClickTicks ? held : 0;
    }
    _values[kHatAcross] = (int(isHeld(kPadRight)) - int(isHeld(kPadLeft))) * kOne;
    _values[kHatDownwards] = (int(isHeld(kPadDown)) - int(isHeld(kPadUp))) * kOne;
}

} // namespace reluva::jedi
