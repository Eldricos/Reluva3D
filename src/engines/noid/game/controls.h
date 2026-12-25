// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's keys and its joystick, on whatever inputs the player has them
// (docs/engines/noid/systems/controls.md).

#pragma once

#include "common/events.h"
#include "common/input_actions.h"
#include "engines/noid/game/command.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::noid {

/** A key pressed, or something else that counts as one. */
struct KeyPress {
    uint32_t key = key::kUnknown;      ///< For what's typed; unknown for anything but a key.
    Command command = Command::kOther; ///< What it asks of a game in play.
};

/** Every control there is, for the launcher's Game Controls: a key each, and the joystick's. */
std::vector<input::Action> controlActions();

/** Turns what the player does into the game's keys and joystick. */
class Controls {
public:
    /** `settings` has the player's own bindings (GameTarget::settings). A cheat has keys nobody can change. */
    explicit Controls(const std::map<std::string, std::string> &settings = {}, bool cheats = false);

    /** The keys the window's event presses. A key held repeats: that's for its caller to do. */
    std::vector<KeyPress> event(const Event &event);
    /** The same for the controllers as they are now, null for one that isn't there. */
    std::vector<KeyPress> controllers(const std::array<const GamepadState *, 2> &pads);

    /** The last key pressed, while it's held. */
    const std::optional<KeyPress> &held() const { return _last; }

    /** The joystick, with each button that's down or was since the last time. */
    Stick stick();
    /** Forgets the buttons that were. */
    void dropButtons() { _tapped = {}; }

    bool cheating() const { return _cheats; }

private:
    std::vector<KeyPress> look(uint32_t key, bool pressing = true);
    void release();

    input::Resolver _keys;
    input::Resolver _joystick;
    bool _cheats;
    std::vector<bool> _down;           // by the keys' actions, in order
    std::array<bool, 2> _buttons = {}; // the joystick's
    std::array<bool, 2> _tapped = {};
    bool _sampled = false; // the controllers, since the game had the player's attention
    std::optional<KeyPress> _last;
    std::optional<size_t> _lastAction; // what it's bound to, if anything
};

} // namespace reluva::noid
