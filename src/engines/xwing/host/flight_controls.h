// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::xwing {

/** What flight takes from the player, for the launcher's Game Controls: every command, and steering. */
std::vector<input::Action> flightActions();

/**
 * Flight's commands from the inputs the player gave them in the launcher
 * (docs/engines/xwing/games/xwa/systems/controls.md). The game's keys are
 * fixed, so a changed command's input is held back and the game's own key,
 * joystick button or steering given in its place. What no change concerns
 * goes through as it is.
 */
class FlightControls {
public:
    /** What the player's inputs become, in order. */
    struct Output {
        std::vector<Event> game;  ///< Keys for the game.
        std::vector<Event> stick; ///< The mouse and arrow keys for FlightStick.
    };

    /** Takes each command changed in `settings` (`binding.<context>.<id>`). */
    void configure(const std::map<std::string, std::string> &settings);
    /** Whether any command has inputs of the player's own; if not, everything goes through as it is. */
    bool active() const { return !_changed.empty(); }
    /**
     * Whether the player flies, and whether the mouse steers: where it
     * doesn't, its movement and its left and right buttons are the game's
     * pointer's, not commands. Lets go of what's held as flight ends.
     */
    void setFlight(bool flying, bool mouseSteers, Output &out);
    /**
     * An event of the window's, turned into what `out` gains by it.
     * @return Whether it's held back; if not, it still goes to the game,
     *         without the mouse movement that was taken out of it.
     */
    bool event(Event &event, Output &out);
    /**
     * The controller's state for a frame (all at rest where none is
     * connected): what's held back is taken out, and the changed steering,
     * fire and roll put in as the sticks and triggers that FlightStick
     * takes them from.
     */
    void controller(GamepadState &pad, Output &out);

private:
    void hold(size_t command, bool down, Output &out);
    void press(size_t command, bool down, Output &out);
    void refresh(Output &out);
    void releaseAll(Output &out);
    void sendKey(uint32_t key, uint16_t mods, bool down, std::vector<Event> &out);
    bool heldBack(const std::string &token) const;
    bool isHeld(size_t command) const { return _held.count(command) != 0; }

    std::vector<size_t> _changed;    // the commands made from inputs here, by their place in the list of them
    std::vector<std::string> _taken; // the inputs held back, other than keys
    input::Resolver _keys;           // one key's press: the commands it's for, and whether it's held back
    input::Resolver _others;         // every other input
    input::Resolver _motion;         // the mouse's movement, for steering
    // Each key held back while it's down, with the commands it holds.
    std::map<uint32_t, std::vector<size_t>> _keysDown;
    std::map<size_t, int> _held;   // how many inputs hold each command held
    std::set<size_t> _othersHold;  // the commands that _others holds
    std::set<size_t> _stale;       // held by _others since before flight: nothing until let go
    std::set<uint32_t> _modifiers; // the Shift, Ctrl and Alt keys the game knows to be down
    uint32_t _buttonsDown = 0;     // the mouse's buttons held back, a bit for each MouseButton
    bool _flying = false;
    bool _mouseSteers = false;
};

} // namespace reluva::xwing
