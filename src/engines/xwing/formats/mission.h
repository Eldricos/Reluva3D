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

/** A mission (`.TIE`, docs/engines/xwing/games/xwa/formats/missions.md): what Reluva knows of it. */
struct Mission {
    /** A place in a region, in the mission's own units. */
    struct Point {
        int x = 0;
        int y = 0;
        int z = 0;
        bool used = false;
    };
    /** Something that has to be so: how much of which craft, and what of them. */
    struct Trigger {
        /** 0 for always and 10 for never. */
        int condition = 0;
        /** What `target` is a number of: 0 for nothing, 1 for a group. */
        int kind = 0;
        int target = 0;
        int amount = 0;
        /** A region, or how near; most conditions have no use for it. */
        int parameter = 0;

        bool operator==(const Trigger &) const = default;
    };
    /** Two triggers, both needed unless `either`. */
    struct Triggers {
        Trigger first;
        Trigger second;
        bool either = false;
    };
    struct Order {
        /** What to do; 0 for no order. */
        int command = 0;
        /** Out of 10. */
        int throttle = 0;
        /** Times, counts or groups, as the command has it. */
        std::array<int, 3> variables{};
        /** Whom to do it to: a trigger's kinds and numbers. */
        struct Target {
            int kind = 0;
            int number = 0;
        };
        /** Those that are both, or with `either` one of the two. */
        struct Targets {
            Target first;
            Target second;
            bool either = false;
        };
        std::array<Targets, 2> targets;
        std::array<Point, 8> path;
    };
    /** What a goal is to the mission: Points only adds to the score. */
    enum class GoalKind { Must, MustNot, Bonus, Points };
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
        /** The player who flies it, from 1; 0 for none. */
        int player = 0;
        /** 0 the worst pilot, 5 the best. */
        int skill = 0;
        /** Waves that follow the first. */
        int waves = 0;
        /** Which difficulties it's in: 0 all, 1 easy, 2 medium, 3 hard, 4 but easy, 5 but hard, 6 and 7 none. */
        int difficulty = 0;
        /** What it carries, by the mission's numbers. */
        ///@{
        int warhead = 0;
        int beam = 0;
        int countermeasure = 0;
        ///@}
        /** It comes once one of the pairs is so, or both, and then the seconds have passed. */
        ///@{
        std::array<Triggers, 2> arrival;
        bool eitherArrival = false;
        int arrivalDelay = 0;
        ///@}
        /** It leaves once this is so and the seconds have passed. */
        ///@{
        Triggers departure;
        int departureDelay = 0;
        ///@}
        /** Where it can start, each in a region. */
        std::array<Point, 4> starts;
        std::array<int, 4> startRegions{};
        std::array<std::array<Order, kOrders>, kRegions> orders;
        /** What it has to do with the mission being won. */
        struct Goal {
            GoalKind kind = GoalKind::Must;
            /** As a trigger's. */
            ///@{
            int condition = 0;
            int amount = 0;
            ///@}
            int points = 0;
            /** The teams it counts for, a bit each. */
            uint32_t teams = 0;
        };
        std::vector<Goal> goals;
        /** Its goals' texts, as the player reads them; empty ones left out. */
        std::vector<std::string> goalTexts;
    };
    /** A goal of a team's, of more than one group: one of the pairs is so, or both. */
    struct TeamGoal {
        /** Must, MustNot or Bonus. */
        GoalKind kind = GoalKind::Must;
        std::array<Triggers, 2> when;
        bool either = false;
        int points = 0;
    };
    struct Message {
        int number = 0;
        std::string text;
        /** Said once one of the pairs is so, or both, and then the seconds have passed. */
        ///@{
        std::array<Triggers, 2> when;
        bool either = false;
        int delay = 0;
        ///@}
        int colour = 0;
    };
    /** A briefing's map: what happens on it, its labels, and what's said. */
    struct Briefing {
        struct Event {
            /** In the briefing's own ticks from its start. */
            int time = 0;
            int what = 0;
            /** As many as `what` takes. */
            std::vector<int> values;
        };
        std::vector<Event> events;
        std::vector<std::string> labels;
        std::vector<std::string> texts;
    };

    int version = 0;
    /** What kind of flight it's for: 0 a melee, 6 a battle's mission, 7 a family mission. */
    int type = 0;
    /** In minutes; 0 for none. */
    int timeLimit = 0;
    /** The names of sides 2 to 5; 0 and 1 are the game's own. */
    std::array<std::string, 4> sides;
    std::array<std::string, kRegions> regions;
    std::array<std::string, 10> teams;
    /** By team; those that are always so or never left out. */
    std::array<std::vector<TeamGoal>, 10> teamGoals;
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

/** The seconds a delay's byte stands for: every one to 20, then in fives and tens. */
int delaySeconds(int code);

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
