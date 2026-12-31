// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/starcraft/formats/trigger.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::starcraft {

/**
 * A list of texts numbered from 1, 0 for none: a .tbl file, or a map's own
 * (docs/engines/starcraft/formats/tbl.md). Fails for one with no list.
 */
Error readStrings(std::span<const uint8_t> data, std::vector<std::string> &out);

/** A text without the bytes that colour and place it on the screen. */
std::string plainText(const std::string &text);

/** A map: its `staredit\scenario.chk` (docs/engines/starcraft/formats/chk.md). */
struct Scenario {
    /** Who or what plays: a player's byte in OWNR. */
    enum Player : uint8_t { kInactive = 0, kRescuable = 3, kUnused = 4, kComputer = 5, kHuman = 6, kNeutral = 7 };

    /** A unit that's there as the map starts. */
    struct Unit {
        uint16_t x = 0; ///< Its centre, in pixels.
        uint16_t y = 0;
        uint16_t type = 0; ///< Its row in units.dat.
        uint8_t player = 0;
    };

    std::string name;
    std::string description;
    uint16_t version = 0;
    uint16_t tileset = 0; ///< For Tileset::nameOf.
    int width = 0;        ///< In tiles.
    int height = 0;
    std::array<uint8_t, 12> players = {};
    std::vector<uint16_t> tiles; ///< For Tileset::draw, in rows.
    std::vector<Unit> units;
    std::vector<std::string> texts; ///< From 1, as readStrings gives them.
    std::vector<Trigger> triggers;
    std::vector<Trigger> briefings; ///< What happens before the map starts.

    /** Reads it; fails without a part the game can't do without. */
    Error open(std::span<const uint8_t> data);
    /** How many of the players are of a kind. */
    int count(Player kind) const;
};

} // namespace reluva::starcraft
