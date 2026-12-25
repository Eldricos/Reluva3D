// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::starfighter {

/** The key of each of the game's `progkey_0` to `progkey_22`, as DirectInput's codes; kNoKey for none. */
using ProgKeys = std::array<uint32_t, 23>;
constexpr uint32_t kNoKey = 255;

/** The keys its installer sets. */
const ProgKeys &installedKeys();

/**
 * What the player flies with, from any input the launcher binds. The game
 * takes one key for each action, chosen before it starts: that's the
 * action's first key, or one no keyboard has where it can't be. Other
 * inputs press it. Sticks and the mouse steer as themselves, turned to the
 * directions they're bound to. The game's menus take their inputs as they are.
 */
class Controls {
public:
    /** Gives the game a key pressed or let go: its DirectInput code. */
    using Send = std::function<void(uint32_t code, bool down)>;

    /** The game's actions, with the inputs its installer sets for them. */
    static std::vector<input::Action> actions();

    /**
     * @param settings With the player's bindings (`binding.flight.<id>`).
     * @param sticks Whether the game has a controller, for sticks to steer
     * by; without one a stick presses keys.
     */
    void configure(const std::map<std::string, std::string> &settings, bool sticks);
    /** The keys to start the game with. */
    const ProgKeys &keys() const { return _keys; }
    /** Flying, or in a menu, where nothing is pressed or held back. */
    void setFlight(bool flight, const Send &send);
    /**
     * Takes an event before the game does. In flight the mouse's movement in
     * it becomes what steers.
     * @return Whether the game is to have the event too.
     */
    bool event(Event &event, const Send &send);
    /**
     * Takes the controller's state (null for none).
     * @return What the game is to have for it: in flight, only what steers.
     */
    GamepadState controller(const GamepadState *state);
    /**
     * Presses and lets go of the game's keys; call after the events.
     * @param now In milliseconds.
     */
    void update(uint32_t now, const Send &send);

private:
    // An input that steers as itself: "axis:0-" on Turn Left, say.
    struct Steer {
        bool mouse = false;
        int axis = 0;      // of GamepadState::axes, or the mouse's 0 for x, 1 for y
        int direction = 0; // of the input that counts: -1, 1, or 0 for both
        int to = 0;        // 0 to turn, 1 to pitch
        float sign = 1;
    };
    struct Pressed {
        uint32_t code = 0;
        uint32_t since = 0;
    };

    float steering(const Steer &steer, float moved) const;
    void letGo(const Send &send);

    ProgKeys _keys = installedKeys();
    input::Resolver _resolver;             // the inputs that press a key
    std::map<std::string, uint32_t> _code; // the key each action with such inputs presses
    std::vector<Steer> _steer;
    std::set<uint32_t> _keysDown; // the player's own
    std::map<std::string, Pressed> _held;
    std::set<std::string> _stale; // held since before the flight: nothing until let go
    bool _flight = false;
};

} // namespace reluva::starfighter
