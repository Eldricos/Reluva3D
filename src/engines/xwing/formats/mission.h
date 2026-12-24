// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reluva::xwing {

/** How many parts of space a mission can be in, and orders a group has in each. */
///@{
constexpr size_t kRegions = 4;
constexpr size_t kOrders = 4;
///@}

/** A mission (`.TIE`, docs/engines/xwing/games/xwa/formats/tie.md): what Reluva knows of it. */
struct Mission {
    /** A place in a region, in the mission's own units. */
    struct Point {
        int x = 0;
        int y = 0;
        int z = 0;
        bool used = false;
    };
    struct Order {
        /** What to do; 0 for no order. */
        int command = 0;
        std::array<Point, 8> path;
    };
    /** Craft that come and act together. */
    struct Group {
        std::string name;
        std::string cargo;
        /** A number of SHIPLIST.TXT's (`SPECIES_1` on). */
        int craft = 0;
        int count = 0;
        /** Whose it is, by the sides' and teams' numbers. */
        ///@{
        int side = 0;
        int team = 0;
        ///@}
        /** Where it can start, each in a region. */
        std::array<Point, 4> starts;
        std::array<int, 4> startRegions{};
        std::array<std::array<Order, kOrders>, kRegions> orders;
        /** Its goals' texts, as the player reads them; empty ones left out. */
        std::vector<std::string> goals;
    };
    struct Message {
        int number = 0;
        std::string text;
    };
    /** What the mission is a briefing's map of: its labels, and what's said. */
    struct Briefing {
        std::vector<std::string> labels;
        std::vector<std::string> texts;
    };

    int version = 0;
    /** The names of sides 2 to 5; 0 and 1 are the game's own. */
    std::array<std::string, 4> sides;
    std::array<std::string, kRegions> regions;
    std::array<std::string, 10> teams;
    std::vector<Group> groups;
    std::vector<Message> messages;
    std::array<Briefing, 2> briefings;
    /** Read out after the mission, as hints, and before it. */
    ///@{
    std::string debriefing;
    std::string hints;
    std::string description;
    ///@}
};

/** Reads a mission; an error, with `out` empty, if it isn't one or is cut short. */
Error parseMission(const std::vector<uint8_t> &data, Mission &out);

/** A skirmish's setup, as the game saves it (`.SKM`). */
struct Skirmish {
    struct Slot {
        /** As Mission::Group::craft; 0 for a slot not used. */
        int craft = 0;
        std::string name;
    };
    std::string name;
    std::array<Slot, 16> slots;
};

/** Reads a skirmish; an error if it isn't one. */
Error parseSkirmish(const std::vector<uint8_t> &data, Skirmish &out);

} // namespace reluva::xwing
