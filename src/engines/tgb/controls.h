// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace reluva::tgb {

/** Every control that Majesty Manor takes, for Game Controls. Names are typed. */
std::vector<input::Action> playActions();

/**
 * The player's controls, as Game Controls binds them, turned into the
 * events of a mouse, which is all the game knows. What's bound to none of
 * them goes on as it is.
 */
class Controls {
public:
    /** With the bindings kept in the settings given, or the defaults; the screen's size. */
    Controls(const std::map<std::string, std::string> &settings, int width, int height);

    /** While something is typed in, keys bound to actions only type. */
    void setTyping(bool isTyping) { _isTyping = isTyping; }
    /** An event as it comes; what the game gets for it is added to `out`. */
    void event(const Event &event, std::vector<Event> &out);
    /** The controllers' state now, `seconds` after the last; null for one that isn't there. */
    void step(const std::array<const GamepadState *, 2> &pads, float seconds, std::vector<Event> &out);

    /** The pointer's place on the screen. */
    ///@{
    int x() const { return int(_x); }
    int y() const { return int(_y); }
    ///@}
    /** Whether something else than the mouse moved it last, so that the system's pointer is elsewhere. */
    bool isSteered() const { return _isSteered; }

private:
    void sample(const Event *cause, std::vector<Event> &out);
    Event mouse(EventType type) const;

    input::Resolver _resolver;
    std::vector<std::string> _reserved; // the inputs that actions are bound to
    uint16_t _mods = 0;
    bool _isTyping = false;
    bool _isSteered = false;
    bool _isPressed = false;
    std::array<bool, 2> _isScrolling{}; // up, down
    int _width;
    int _height;
    float _x;
    float _y;
};

} // namespace reluva::tgb
