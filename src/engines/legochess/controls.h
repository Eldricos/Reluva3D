// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace reluva::legochess {

/** The game's controls as Game Controls lists them (docs/engines/legochess/systems/controls.md). */
const std::vector<input::Action> &actions();

/**
 * Turns the player's input into what the game's own program reads: the
 * mouse, and its own key for each control, whatever the player has bound
 * to it. While a name is typed, the keyboard and mouse go as they are.
 */
class Controls {
public:
    /** @param settings The game's, with the bindings changed. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    // Where the program's input goes. A mouse event whose place is that of
    // the one before is for wherever the program's pointer is by then,
    // moved by its moveX and moveY.
    std::function<void(const Event &)> send;

    /** Takes an event; `typing` as the program has a text field open. */
    void event(const Event &event, bool typing);
    /** The state of controller `player` (0 or 1), or null for none, before each update. */
    void controller(int player, const GamepadState *state) { _resolver.controller(player, state); }
    /** Once for each look at the input, after its events; `width` is the picture's. */
    void update(bool typing, uint64_t now, int width);
    /** Lets everything go, as the game loses the player's input. */
    void release();

private:
    // Whether it changed.
    bool setTyping(bool typing);
    bool isOn(const char *id) const;
    // Presses and lets go of what differs from what the program has.
    void sync();
    void movePointer(uint64_t now, int width);
    void sendKey(uint32_t key, bool down, bool repeat = false) const;
    void sendButton(MouseButton button, bool down) const;

    input::Resolver _resolver;
    std::vector<std::string> _bound; // every input bound to a control
    bool _typing = false;
    bool _focused = true;
    // Whether the controls work: an input still held from before the game
    // had the player's input doesn't press its control until let go.
    bool _armed = false;
    std::set<uint32_t> _plainKeys; // held, and sent as they are
    std::set<MouseButton> _plainButtons;
    std::set<uint32_t> _sentKeys; // as the program has them
    std::set<MouseButton> _sentButtons;
    int _mouseX = 0;
    int _mouseY = 0;
    // The pointer's movement by its controls that's less than a pixel yet.
    float _partX = 0;
    float _partY = 0;
    uint64_t _last = 0;
};

} // namespace reluva::legochess
