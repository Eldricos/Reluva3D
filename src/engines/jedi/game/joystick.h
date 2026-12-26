// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "engines/jedi/world/fixed_math.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::jedi {

/**
 * The game's joystick, for which a controller stands in: its left stick,
 * its four buttons, A, B, X and Y from the first, and its directions as the
 * hat (docs/engines/jedi/games/darkforces/systems/moving.md#the-joystick).
 */
class Joystick {
public:
    /** What does an action, by its number in the settings. */
    enum Input : uint8_t {
        kNothing,
        kAcross,
        kDownwards,
        kButton,      // the first of four, and so are the next two
        kClick = 7,   // held since it was pressed, but for a second press soon after a first
        kDouble = 11, // pressed again within a fifth of a second, and held
        kHatAcross = 15,
        kHatDownwards,
        kInputs
    };

    /** Takes a controller's state, at a frame's time in ticks. */
    void read(const GamepadState &pad, uint32_t clock);
    /** As if let go of. */
    void release() { *this = Joystick(); }
    /** From -1 to 1, right and down positive; a button is 0 or 1. */
    Fixed value(uint8_t input) const { return input < kInputs ? _values[input] : 0; }

    /** What the game makes of a stick at `place`, from -1 to 1: nothing near the middle, and then by steps (0xe5ca0). */
    static Fixed curve(float place);

private:
    static constexpr size_t kButtons = 4;

    std::array<Fixed, kInputs> _values{};
    std::array<uint32_t, kButtons> _letGo{}; // when each last was
};

} // namespace reluva::jedi
