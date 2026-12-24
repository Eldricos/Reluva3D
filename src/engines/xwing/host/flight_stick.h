// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "emulation/x86/joystick.h"

#include <string>

namespace reluva::xwing {

/** When the mouse steers the ship (the `mousestick` setting). */
enum class MouseFlight {
    kWithoutController, ///< Only while no controller is connected.
    kAlways,
    kNever,
};

/** The setting's value as a choice; kWithoutController for anything unknown. */
MouseFlight mouseFlight(const std::string &setting);

/**
 * The one joystick the game is given, which it asks for before it lets a
 * pilot fly: the player's controller, the mouse and the arrow keys together
 * (docs/engines/xwing/games/xwa/systems/controls.md). It's always there and
 * never changes shape, since the game asks what its joystick has only once
 * (0x504df7).
 */
class FlightStick {
public:
    /** A stick at rest, steered by the mouse when `mouse` says. */
    explicit FlightStick(MouseFlight mouse = MouseFlight::kWithoutController) : _mouse(mouse) {}

    /** What the joystick has, for the game to be told. */
    static x86::Joysticks::Device device();

    /** Whether the mouse steers, with a controller connected or not. */
    bool mouseSteers(bool controller) const {
        return _mouse == MouseFlight::kAlways || (_mouse == MouseFlight::kWithoutController && !controller);
    }
    /**
     * The mouse or an arrow key, while the player flies; other events are ignored.
     * @param mouse Whether the mouse steers (mouseSteers).
     */
    void event(const Event &event, bool mouse);
    /** Lets everything go: flight is over, or the window has lost its focus. */
    void release();
    /**
     * The joystick now, `seconds` after it was last asked for.
     * @param controller The player's, or nullptr for none.
     */
    x86::Joysticks::State sample(const GamepadState *controller, float seconds);

private:
    // An axis of the stick, -1 to 1, as the mouse and the keys hold it.
    struct Axis {
        float mouse = 0;
        float keys = 0;
        bool less = false; // the arrow to the left, or up, is held
        bool more = false;
    };

    MouseFlight _mouse;
    Axis _x;
    Axis _y;
    uint32_t _buttons = 0; // the mouse's, as the joystick's
};

} // namespace reluva::xwing
