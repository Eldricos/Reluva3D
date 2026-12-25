// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/** Every control the part's play reads, for Game Controls (docs/engines/paganitzu/systems/menu.md#in-reluva). */
std::vector<input::Action> playActions(int part);

/** What a press asks for, in the room or in a box or menu. */
enum class Command {
    kMenu,
    kPause,
    kGiveUp,     ///< A life, to start the room again.
    kStartAgain, ///< The same, once Al is dead.
    kUseThing,   ///< Part 2's: an amulet is put down.
    kUp,
    kDown,
    kOther, ///< The other of two answers.
    kSelect,
    kBack,
};

/**
 * The player's controls, as Game Controls binds them. What's held moves Al;
 * a press is remembered until it's taken, or the room gives way to a box.
 */
class Controls {
public:
    /** With the bindings kept in the settings given, or the defaults where there are none. */
    Controls(int part, const std::map<std::string, std::string> &settings);

    /** The controller's state now, or null for none; then the events that have come since. */
    ///@{
    void controller(const GamepadState *state);
    void event(const Event &event);
    ///@}

    /** Whether a box or the menu is up, rather than the room played. Forgets what was pressed. */
    void setInBox(bool on);
    /** Whether the keyboard only types text, and moves and selects nothing. Forgets what was pressed. */
    void setTyping(bool on);
    /** The step the arrows ask for: 1, -1, 16 or -16, or 0. */
    int step() const;
    bool isHeld(Command command) const;
    /** Whether it was pressed since it was last taken. */
    bool take(Command command);
    /** The same for any key at all, or what selects. Forgets every press. */
    bool takeAnyKey();
    /** Forgets every press and digit. */
    void forget();

    /** Whether the keys that ask for a code are held together: Ctrl, A and L. */
    bool codeKeysHeld() const;
    /** The next digit typed, of those not taken yet. */
    std::optional<int> takeDigit();
    /** The same of the text typed, with '\r' for Enter, '\b' for Backspace and '\x1b' for Escape. */
    std::optional<char> takeCharacter();

private:
    void typeKey(const Event &event);
    void sample(bool remember);

    std::vector<input::Action> _actions;
    input::Resolver _resolver;
    input::ActionEdges _edges;
    bool _isTyping = false;
    bool _isSettled = false; // no controller, and nothing has come since it was last looked for
    std::set<std::string> _pressed;
    bool _anyKeyPressed = false;
    std::set<uint32_t> _keys;
    std::deque<int> _digits;
    std::deque<char> _characters;
};

} // namespace reluva::paganitzu
