// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::factor5 {

/** How many commands the game's *Controls* menu and its fixed keys have between them. */
constexpr size_t kCommands = 34;

/**
 * The controls of the pilot who's flying, as the game holds them
 * (docs/engines/factor5/games/rogue/systems/controls.md): what each device
 * has for each command, by the command's number.
 */
struct PilotControls {
    bool padOn = false;
    bool mouseOn = false;
    bool keysOn = false;
    /** The controller's axis that climbs, turns and speeds up: 1, 2 and 3 are X, Y and Z; 0 for none. */
    std::array<uint16_t, 3> padAxes{};
    /** Buttons as bits, 0 for none: 1 to 0x200 the controller's ten, 0x1000 and on its hat's up, right, down, left. */
    std::array<uint16_t, kCommands> padButtons{};
    std::array<uint16_t, kCommands> mouseButtons{};        ///< Left, right and middle: 1, 2 and 4; 0 for none.
    std::array<std::array<uint16_t, kCommands>, 3> keys{}; ///< DirectInput's key codes, 0 for none.
};

/** DirectInput's code for a key of Reluva's (`key::`), 0 for none. */
uint8_t directInputKey(uint32_t key);

/** The game's commands as the launcher's actions, with the inputs a new pilot has for each. */
std::vector<input::Action> flightActions();

/**
 * The controls the player has set in the launcher, in flight. The game
 * reads its devices itself, so an action bound here is worked by the
 * pilot's own input for it: a key pressed for a button, or the stick's axis
 * for another. What's bound, and what the pilot had for an action bound
 * elsewhere, doesn't reach the game as itself. Actions not set here, and
 * the game's menus, are left alone.
 */
class FlightControls {
public:
    /** A key given to the game: DirectInput's code for it. */
    using SendKey = std::function<void(uint8_t code, bool down)>;

    /** From the game's settings (`binding.flight.<id>`). */
    void configure(const std::map<std::string, std::string> &settings);
    /** Whether any action is set in the launcher; with none, nothing else needs calling. */
    bool active() const { return !_bound.empty(); }
    /** The pilot's controls now, and whether they fly the ship: not in a menu, or as a mission ends. */
    void setFlight(bool flying, const PilotControls &pilot, const SendKey &send);
    /**
     * Takes an event, and holds back from the game what's bound in flight:
     * the mouse's movement is taken out of `event` along a bound direction.
     * @return Whether the rest of the event is held back too.
     */
    bool event(Event &event, const SendKey &send);
    /**
     * Works the actions held, once for each of the game's frames: it reads
     * its devices once in each, so a key goes down for a frame at least.
     * @param pad The player's controller; on return, what the game is to be given.
     */
    void update(GamepadState &pad, const SendKey &send);
    /** The mouse's buttons pressed for actions the pilot has only those for, as bits; after update(). */
    uint16_t mouseButtons() const { return _mouseButtons; }

private:
    struct Bound {
        size_t command = 0;
        std::string digital;  // the resolver's action for its keys and buttons
        std::string analogue; // and for its axes
        bool armed = false;   // let go of since flight began, so it can be pressed
    };

    bool isBound(size_t command) const { return _commands.count(command) != 0; }
    bool heldBack(const std::string &token, const std::function<bool(size_t)> &pilotHas) const;
    void steer(GamepadState &pad, std::set<size_t> &steered) const;
    void releaseAll(const SendKey &send);
    void press(std::set<uint8_t> keys, const SendKey &send);

    input::Resolver _resolver;
    std::vector<Bound> _bound;
    std::set<size_t> _commands;                         // the commands bound
    std::vector<std::string> _reserved;                 // every input bound
    std::map<size_t, std::vector<std::string>> _motion; // the mouse's movement bound, by command
    uint16_t _chordMods = 0;                            // the modifiers bindings ask for with a key
    PilotControls _pilot;
    bool _flying = false;
    bool _focused = true;
    std::set<uint32_t> _heldBack; // the player's keys the game wasn't given
    std::set<MouseButton> _heldBackButtons;
    std::set<uint8_t> _keys; // the game's keys held for actions
    uint16_t _mouseButtons = 0;
};

} // namespace reluva::factor5
