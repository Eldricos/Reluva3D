// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "common/input_actions.h"
#include "engines/wof/game/flow.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::wof {

/** The game's controls as Game Controls lists them (docs/engines/wof/systems/controls.md). */
const std::vector<input::Action> &actions();

/**
 * Turns the player's input into the keys the game asks for, by what they've
 * bound to each control. What a key means depends on what's being asked, so
 * each question has its own controls, and letters are typed as they are.
 */
class Controls {
public:
    /** @param settings The game's, with the bindings changed. */
    explicit Controls(const std::map<std::string, std::string> &settings);

    /** The key the game gets for an event, if it gets one. */
    std::optional<uint32_t> event(const Event &event, Question asked);
    /** The same for the controllers, once for each look at the input, after its events; null for one that isn't there. */
    std::optional<uint32_t> look(const std::array<const GamepadState *, 2> &pads, Question asked);

private:
    std::optional<uint32_t> keyFor(const Event &event);

    input::Resolver _event; // what one event alone presses, so that a key held down repeats
    input::Resolver _held;  // what's held on a controller, which presses once
    input::ActionEdges _edges;
    std::string _context;     // _event's
    std::string _heldContext; // and _held's
};

} // namespace reluva::wof
