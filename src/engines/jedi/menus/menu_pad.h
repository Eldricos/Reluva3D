// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace reluva::jedi {

/** The controls of the menus and cut scenes that the launcher lists: a pointer without a mouse, its button and Esc. */
std::vector<input::Action> menuActions();

/**
 * A controller, or whatever else the launcher has for them, in the menus and
 * cut scenes, as events of the mouse and the keyboard. The original has
 * nothing of the kind.
 */
class MenuPad {
public:
    /** @param bindings The launcher's settings for the game. */
    explicit MenuPad(const std::map<std::string, std::string> &bindings = {});

    /** What the player did otherwise: the pointer goes on from where the mouse has it. */
    void handle(const Event &event);
    /** The controller's state, if there's one. @param now In milliseconds. */
    void read(const GamepadState *pad, uint64_t now);
    /** The next thing done with it; false if there's none. */
    bool poll(Event &event);
    /** Starts anew: what's held has to be let go of before it counts. */
    void release();

private:
    void press(const char *action, bool &isDown, EventType down, EventType up);

    input::Resolver _resolver;
    std::deque<Event> _events;
    float _x = 160;
    float _y = 100;
    bool _isPressed = false;
    bool _isLeaving = false;
    bool _isArmed = false;
    uint64_t _last = 0;
};

} // namespace reluva::jedi
