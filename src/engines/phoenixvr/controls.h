// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva::phoenixvr {

/**
 * Every control the game reads in play, for Game Controls: the pointer,
 * its two buttons, and the keys it acts on (docs/engines/phoenixvr/games/
 * shmummy/systems/controls.md).
 */
std::vector<input::Action> playActions();

/**
 * The player's controls, as Game Controls binds them, turned into what the
 * game reads: the pointer's moves, its buttons, and keys. Fed every event
 * and, each step, the controllers; the plain mouse moves the pointer as
 * well, unless its movement is bound to an action, and a key no action is
 * bound to still reaches the game.
 */
class Controls {
public:
    /** With the bindings kept in the settings given, or the defaults where there are none. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** A key, mouse or focus event, as it comes. */
    void event(const Event &ev);

    /** The controllers' state at a step, `seconds` after the last; null for one not there. */
    void step(const std::array<const GamepadState *, 2> &pads, float seconds);

    /** The pointer's move since the last call, in the mouse's own units, whole ones only. */
    std::pair<int, int> takeMove();

    /** Whether the game's left or right button is held now. */
    ///@{
    bool left() const { return _held[kLeft]; }
    bool right() const { return _held[kRight]; }
    ///@}
    /** Whether a button was pressed since the last call, though let go since. */
    bool takePressed(bool rightButton);

    /** Keys pressed and let go since the last call, in order: Reluva's key codes, and whether down. */
    std::vector<std::pair<uint32_t, bool>> takeKeys();

    /** Whether Esc or the space bar, by whatever the player bound them to, was pressed since the last call. */
    bool takeSkip();

private:
    enum Digital { kLeft, kRight, kEscape, kSpace, kJumpA, kJumpS, kDigitals };

    void sample();

    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::array<bool, kDigitals> _held{};
    std::array<bool, 2> _pressed{};
    std::vector<std::pair<uint32_t, bool>> _keys;
    bool _skip = false;
    float _moveX = 0;
    float _moveY = 0;
};

} // namespace reluva::phoenixvr
