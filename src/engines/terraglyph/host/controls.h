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

namespace reluva::terraglyph {

/**
 * The game's controls, as the launcher's Game Controls lists them: the
 * pointer, its button and Escape (systems/running.md). A name typed in
 * the Guest Book is text, not a control, and goes to the game as it is.
 */
std::vector<input::Action> controlActions();

/**
 * Turns the window's input into the game's, through the controls as the
 * player has bound them: the pointer moved by any input bound to it, the
 * button and Escape pressed by theirs. The mouse's own movement always
 * moves the pointer; its left button and the Escape key work only while
 * bound. Any other key or button goes to the game, unless an action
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
    void sendEscape(bool down);
    bool reserved(const std::string &token) const;

    Send _send;
    input::Resolver _resolver;
    std::vector<std::string> _bound; // every input bound to an action
    std::set<uint32_t> _keysPassed;  // held, and given to the game as they are
    std::set<MouseButton> _buttonsPassed;
    float _x = 320; // the pointer, in the picture
    float _y = 240;
    bool _button = false; // as last given to the game
    bool _escape = false;
    bool _focused = true;
    bool _armed = false;
    uint64_t _last = 0; // the last tick's time, once there's been one
    bool _timed = false;
};

} // namespace reluva::terraglyph
