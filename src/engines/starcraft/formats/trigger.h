// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::starcraft {

/**
 * What a map or a kind of game makes happen, and when: a map's `TRIG` or
 * `MBRF` section, or a .trg file (docs/engines/starcraft/formats/trigger.md).
 */
struct Trigger {
    /** What has to be so. What a field means depends on the kind. */
    struct Condition {
        uint32_t location = 0; ///< From 1; 0 for none.
        uint32_t group = 0;    ///< Whose: a player or a group of them.
        uint32_t number = 0;
        uint16_t unit = 0;
        uint8_t comparison = 0;
        uint8_t kind = 0;
        uint8_t resource = 0; ///< Or a score, or a switch.
        uint8_t flags = 0;
    };

    /** What it does. */
    struct Action {
        uint32_t location = 0;
        uint32_t text = 0;  ///< Its number in the map's texts; 0 for none.
        uint32_t sound = 0; ///< The same, for the file's name.
        uint32_t time = 0;  ///< In milliseconds, or seconds for a countdown.
        uint32_t group = 0;
        uint32_t target = 0; ///< A second group or location, a number, a switch, or a script's name.
        uint16_t unit = 0;   ///< Or a score, a resource or an alliance.
        uint8_t kind = 0;
        uint8_t count = 0; ///< Or how to change a number, or an order.
        uint8_t flags = 0;
    };

    std::vector<Condition> conditions;    ///< Without the empty ones.
    std::vector<Action> actions;          ///< The same.
    std::array<uint8_t, 28> players = {}; ///< 1 for each player and group it runs for.
};

/** Reads a list of them; with `briefing`, a `MBRF`'s, whose actions are of other kinds. */
Error readTriggers(std::span<const uint8_t> data, bool briefing, std::vector<Trigger> &out);

/** What a condition or an action is called; "?" for a kind that isn't known. */
///@{
std::string conditionName(uint8_t kind);
std::string actionName(uint8_t kind, bool briefing);
///@}

/** A kind of custom game, a .got file (docs/engines/starcraft/formats/got.md). */
struct GameKind {
    std::string name;
    std::string choice; ///< What its choices are of, such as minutes; may be empty.
    uint16_t kind = 0;
    uint16_t variant = 0; ///< Which of its choices this is, from 1.
    uint32_t value = 0;   ///< The choice's number.

    Error open(std::span<const uint8_t> data);
};

} // namespace reluva::starcraft
