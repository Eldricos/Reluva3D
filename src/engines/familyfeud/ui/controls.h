// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "common/system.h"
#include "engines/familyfeud/ui/host.h"

#include <array>
#include <cstddef>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/** Every control the game reads, for Game Controls; names and answers are typed besides. */
std::vector<input::Action> playActions();

/**
 * The player's controls, as Game Controls binds them, turned into the keys
 * the game knows. A key pressed before the game asks for one is kept, as the
 * PC's keyboard does, and is taken for what it's then asked for.
 */
class Controls {
public:
    /** With the bindings in `settings`, or the game's own where there are none. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** A key, text or focus event, as it comes. */
    void event(const Event &event);
    /** The controllers as they are now; null for one that isn't there. */
    void controllers(const std::array<const GamepadState *, 2> &pads);
    /** Whether a line is typed: letters are then the text that comes, not the keys. */
    void setTyping(bool typing) { _typing = typing; }

    /** Takes the first key pressed and not taken yet, as what it is for what's asked. */
    std::optional<Key> take(Asked asked);

private:
    /** Something pressed: the letter on it, if any, and what it's bound to. */
    struct Press {
        Key letter = kOtherKey;
        std::vector<size_t> actions;
    };
    struct Context {
        std::string name;
        input::Resolver resolver;
    };

    std::vector<size_t> newlyHeld(bool repeated);
    void add(Press press);

    std::vector<Context> _contexts;
    std::vector<bool> _held; // by action
    std::deque<Press> _presses;
    std::vector<size_t> _typedActions; // what the key whose text comes next is bound to
    bool _typing = false;
};

} // namespace reluva::familyfeud
