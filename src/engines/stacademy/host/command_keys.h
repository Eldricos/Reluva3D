// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::stacademy {

class Player;

/**
 * The game's commands given by the inputs set for them in Game Controls.
 * Only those with a binding of their own there are Reluva's: their keys in
 * the game stop working, and the rest keep theirs. In play an input so
 * bound doesn't reach the game as itself; in its menus and films it does.
 */
class CommandKeys {
public:
    /** From the game's settings (`binding.bridge.<id>`). */
    explicit CommandKeys(const std::map<std::string, std::string> &settings);
    /** The commands with a binding of their own, by the game's numbers. */
    std::set<int> taken() const;
    /**
     * Takes an event, giving the player the commands it presses.
     * @return Whether the game isn't to have it; the movement of a mouse
     *         axis that's bound is taken out of `event`.
     */
    bool event(Event &event, Player &player);
    /**
     * Takes a controller's state, null when there's none, and takes what's
     * bound out of it in play.
     */
    void controller(int index, GamepadState *state, Player &player);
    /** Forgets what's held, whose releases a pause would miss. */
    void clear();
    /** Once for each turn of the engine's loop, after its events. */
    void update(Player &player);

private:
    void give(Player &player);
    bool withheld(Event &event, bool submenu) const;

    std::vector<input::Action> _actions;
    std::vector<std::string> _reserved;
    uint16_t _modifiers; // those a binding uses, and Shift
    input::Resolver _resolver;
    input::ActionEdges _edges;
};

} // namespace reluva::stacademy
