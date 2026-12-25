// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"
#include "engines/agi/game/input.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace reluva::agi {

/**
 * Every control Mixed-Up Mother Goose has, for Game Controls
 * (docs/engines/agi/games/mumg/systems/input.md).
 */
std::vector<input::Action> playActions();

/**
 * The player's controls, as Game Controls binds them, turned into what the
 * interpreter takes. Fed every event and, each turn, the controllers. A key
 * bound to none of the actions still types its character.
 */
class Controls {
public:
    /** With the bindings kept in the settings given, or the defaults where there are none. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** While a line is typed in, letters bound to actions only type. */
    void setTyping(bool on) { _typing = on; }
    /** A key, text or focus event, as it comes; what it does goes to the queue. */
    void event(const Event &ev, InputQueue &queue);
    /** The controllers' state now; null for one not there. */
    void step(const std::array<const GamepadState *, 2> &pads, InputQueue &queue);

private:
    void sample(InputQueue &queue);

    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::vector<bool> _held; // each of the actions that is a key
    uint8_t _direction = 0;
    bool _typing = false;
};

} // namespace reluva::agi
