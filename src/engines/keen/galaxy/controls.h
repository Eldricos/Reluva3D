// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the player wants in episodes 4 and 5. See
// docs/engines/keen/systems/galaxy-steps.md#controls.

namespace reluva::keen::galaxy {

/** What's held, as the keys, a joystick or a demo have it. */
struct Controls {
    int x = 0; ///< -1 for left, 1 for right.
    int y = 0; ///< -1 for up, 1 for down.
    bool jump = false;
    bool pogo = false;

    /** Whether any direction is held. */
    bool moving() const { return x != 0 || y != 0; }
};

/** A button that does something each time it's pressed. */
struct Button {
    bool held = false;
    bool used = false; ///< Since it was pressed.

    /** Whether it has just been pressed; from then on it hasn't. */
    bool take() {
        if (!held || used)
            return false;
        used = true;
        return true;
    }
    /** Has it as it is now; one let go can be used again. */
    void set(bool on) {
        held = on;
        used = used && on;
    }
};

/** What the game makes of the buttons. */
struct Buttons {
    Button jump;
    Button pogo;
    Button shoot;
    bool upUsed = false; ///< Up has opened or switched something since it was pressed.
    int pogoTicks = 0;   ///< How long pogo has been held, where both buttons together shoot.

    /** Whether any of them is down. */
    bool any() const { return jump.held || pogo.held || shoot.held; }
};

} // namespace reluva::keen::galaxy
