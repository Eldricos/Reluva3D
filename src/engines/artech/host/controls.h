// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::artech {

/**
 * Wheel of Fortune 2003's controls, as the launcher's Game Controls lists
 * them: the pointer, its button, and the keys the game acts on besides
 * typing (Escape, Enter and Up). Letters, digits, Space and Backspace are
 * text, names and solves typed, and go to the game as they are.
 */
std::vector<input::Action> controlActions();

/**
 * Turns the window's input into the game's, through the controls as the
 * player has bound them: the pointer moved by any input bound to it, the
 * button and the keys pressed by theirs. The mouse's own movement always
 * moves the pointer; its left button, Escape, Enter and Up work only
 * while bound. Any other key or button goes to the game, unless an action
 * takes it.
 */
class Controls {
public:
    /** Where the game's input goes, as Player::input takes it. */
    using Send = std::function<void(const Event &)>;

    /** @param settings the game's, as GameTarget::settings has them: its bindings. */
    Controls(const std::map<std::string, std::string> &settings, Send send);

    /** An event from the window. */
    void event(const Event &ev);
    /**
     * Each tick: the controllers' state (none where one isn't there), and
     * the pointer moved for the time since the last.
     * @param now in milliseconds.
     */
    void update(uint64_t now, const std::array<std::optional<GamepadState>, 2> &pads);
    /** Lets go of everything held, as before a pause; the next tick starts afresh. */
    void release();

private:
    void sync();
    void sendButton(bool down);
    void sendKey(size_t which, bool down);
    bool reserved(const std::string &token) const;

    Send _send;
    input::Resolver _resolver;
    std::vector<std::string> _bound; // every input bound to an action
    std::set<uint32_t> _keysPassed;  // held, and given to the game as they are
    std::set<MouseButton> _buttonsPassed;
    bool _button = false;           // as last given to the game
    std::array<bool, 3> _keys = {}; // Escape, Enter, Up, as last given
    bool _focused = true;
    bool _armed = false;
    uint64_t _last = 0; // the last tick's time, once there's been one
    bool _timed = false;
};

} // namespace reluva::artech
