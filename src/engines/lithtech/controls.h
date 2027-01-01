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

namespace reluva::lithtech {

/**
 * Mini Golf Master 2's controls, for Game Controls: what it can be told on
 * a hole ("play") and in its menus ("menus"), each with the inputs it has
 * of its own (docs/engines/lithtech/games/mgm2/systems/controls.md).
 */
std::vector<input::Action> controlActions();

/**
 * The inputs chosen in Game Controls, made into the keys the game knows. An
 * action on its own inputs is the game's affair. One bound to others
 * loses its own, and its key is pressed while an input chosen for
 * it is held. On the game's thread only, but for configure(), before it.
 */
class Controls {
public:
    /** What to give the game at a frame, besides the events it gets as they are. */
    struct Frame {
        struct Press {
            uint32_t key; // Reluva's
            bool down;
        };
        std::vector<Press> keys;
        float aim = 0; // the mouse moved this far across
    };

    /** Takes the actions bound otherwise, from `settings` (binding.<context>.<id>). */
    void configure(const std::map<std::string, std::string> &settings);
    /** Whether any action is bound otherwise; if not, every event is the game's as it is. */
    bool active() const { return !_contexts.empty(); }
    /** Which of the two lists holds: a hole in play, or the menus. What's held is let go as it changes. */
    void setPlaying(bool playing);
    /**
     * Takes note of an event.
     * @return Whether the game gets it too. A movement may have lost the
     *         part of it that's bound.
     */
    bool pass(Event &event);
    /** The controller as it is now, or none. */
    void controller(const GamepadState *pad) { _resolver.controller(0, pad); }
    /** Takes out of a controller's state what the game isn't to have as its joystick. */
    void mask(GamepadState &pad) const;
    /** Ends a frame: the keys pressed and let go since the last. */
    Frame frame();

private:
    struct Context {
        std::vector<std::string> taken; // the inputs the game doesn't get
        std::map<std::string, uint32_t> keys;
        bool aim = false; // Aim Freely is bound otherwise
    };
    const Context *current() const;
    bool taken(const Event &event) const;
    void letGo();

    input::Resolver _resolver;
    std::map<std::string, Context> _contexts;
    std::string _context = "menus";
    std::set<std::string> _held;  // actions whose key is down in the game
    std::set<uint32_t> _gameKeys; // keys and buttons the game was given as they are
    std::set<MouseButton> _gameButtons;
    std::vector<Frame::Press> _due;
    bool _focused = true;
    bool _armed = false; // an input held as the list changes waits until it's let go
};

} // namespace reluva::lithtech
