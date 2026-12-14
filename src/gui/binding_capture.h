// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What Game Controls' Add Binding listens for, and what it calls a binding:
// one input that moves away from where it rested when listening began, as
// the token the action resolver reads (common/input_actions.h).

#include "common/events.h"
#include "common/input_actions.h"
#include "common/settings.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::capture {

/** What a capture found: a token, an error (more than one input moved), or nothing yet. */
struct Found {
    std::string token;
    std::string error;
};

/**
 * Whether an analogue action takes a whole axis (steering: both ways)
 * rather than one direction of it, as its default bindings do.
 */
bool wholeAxis(const input::Action &action);

/**
 * A player's controller, calibrated as the game reads it: its buttons as
 * pad: and axes as axis:, and as physical: and physicalaxis: only for an
 * input the standard layout doesn't have (a wheel's extra buttons).
 * @param rest the sample when listening began; what's held in it is ignored
 * @param player 0 or 1
 */
Found controllerInput(const GamepadState &rest, const GamepadState &now, int player, bool wholeAxis);

/** Raw axes and buttons of a player's pedals or shifter. */
struct Device {
    std::vector<float> axes;
    uint32_t buttons = 0;
};

/**
 * A player's standalone pedals or shifter. A calibrated pedal (`pedals`)
 * gives the standard axis it drives (axis:5+ for the accelerator, axis:4+
 * for the brake, clutch:N); anything else its raw pedal or shifter token.
 * @param pedals the pedals' calibration, or null for a shifter
 */
Found deviceInput(const Device &rest, const Device &now, int player, bool wholeAxis,
                  const settings::PedalProfile *pedals);

/**
 * A binding as the launcher shows it ("Right Trigger", "Player 2 Left
 * Stick Up", "Ctrl+A"); a token it doesn't know is shown as it is.
 * @param driving name the axes a driving game uses by what they drive
 */
std::string bindingName(const std::string &token, bool driving);

/** The standard pad buttons held in `buttons` (GamepadState::buttons), by name; "None" when none are. */
std::string padButtonsHeld(uint32_t buttons);

/** A device's physical buttons held, numbered as bindings number them ("Button 0, Button 3"); "None" when none are. */
std::string deviceButtonsHeld(uint32_t buttons);

/** An action context's id as a heading: "virtual-joysticks" is "Virtual Joysticks". */
std::string contextName(const std::string &context);

} // namespace reluva::capture
