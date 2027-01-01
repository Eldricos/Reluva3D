// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/adventure_pointer.h"
#include "common/events.h"
#include "common/system.h"
#include "common/types.h"

#include <map>
#include <string>
#include <vector>

namespace reluva::director {

/**
 * The mouse and the keys of a movie and its boxes, which the player's Game
 * Controls can put on anything else: a controller moves the pointer and
 * clicks. Without settings events come as they are.
 */
class Input {
public:
    explicit Input(System &system) : _sys(system) {}

    /** The controls, for the launcher to offer. */
    static std::vector<input::Action> actions() { return input::AdventurePointer::actions(kCommands); }
    /** Takes the player's own controls from the game's settings. */
    void configure(const std::map<std::string, std::string> &settings);

    bool poll(Event &event);
    /** Shows a picture, with the pointer on it where it isn't the mouse's. */
    void show(const Surface &screen);
    /** Whether the pointer on the picture has moved since it was shown. */
    bool hasMoved() const { return _hasMoved; }
    /** Whether what is typed is text: then no key does anything else. */
    void setTextInput(bool isOn);

private:
    static constexpr input::PointerCommands kCommands = input::PointerCommands::kBasic;

    System &_sys;
    input::AdventurePointer _pointer;
    int _width = 0; // of what was last shown
    int _height = 0;
    bool _isDrawn = false; // the pointer, in place of the mouse's
    bool _hasMoved = false;
    bool _bindsKeys = false;
};

} // namespace reluva::director
