// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "engines/gamepp/native_game.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** All that the player can do, for the launcher to bind to any input. */
std::vector<input::Action> controlActions();

/**
 * Turns what the player's inputs are bound to into the keys and buttons
 * that the game knows each action by
 * (docs/engines/gamepp/systems/controls.md).
 */
class Controls {
public:
    /** @param settings The launcher's, with the bindings that aren't the defaults. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** The key of each action that the game looks up in its list, by the action's number. */
    void setKeyboard(const std::vector<int32_t> &keys);

    /** @return Whether it's for an action, and so not for the game as it is. */
    bool event(const Event &event);
    /** Whether an action is known to the game by that key, as Windows numbers it. */
    bool isAnActions(uint32_t virtualKey) const;
    /** The controllers' state now; null for one not there. */
    void controllers(const std::array<const GamepadState *, 2> &pads);

    struct Change {
        bool isKey = false;
        uint32_t code = 0; ///< A key as Windows numbers it, or a NativeGame::Button.
        bool down = false;
    };
    /** What has been pressed or let go since the last call. */
    std::vector<Change> changes();
    /** How far the pointer is pushed by what isn't a mouse, -1 to 1 right and down. */
    std::array<float, 2> push() const;

private:
    bool isChord(const Event &event) const;

    input::Resolver _resolver;
    std::vector<std::string> _bound;
    std::vector<uint32_t> _keys; ///< Of each action, in the order of the table of them.
    std::vector<bool> _held;
};

} // namespace reluva::gamepp
