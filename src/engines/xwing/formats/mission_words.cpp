// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/formats/mission_words.h"

#include <vector>

namespace reluva::xwing {

namespace {

constexpr int kNever = 10;

// By the switch at 0x4d3444 and the one at 0x4d34fc; empty for one the game never finds so.
constexpr std::array<const char *, 60> kConditions = {
    "always",
    "arrived",
    "destroyed",
    "attacked",
    "captured",
    "inspected",
    "boarded",
    "docked",
    "disabled",
    "still there",
    "never",
    "",
    "finished their mission",
    "won what they must",
    "failed what they must",
    "",
    "",
    "won their bonus",
    "failed their bonus",
    "",
    "called for reinforcements",
    "without shields",
    "with half their hull",
    "without warheads",
    "with systems disabled",
    "not arrived",
    "not attacked",
    "not disabled",
    "not captured",
    "not inspected",
    "being boarded",
    "not boarded",
    "being docked with",
    "not docked",
    "with half their shields",
    "with a quarter of their shields",
    "with three quarters of their hull",
    "with a quarter of their hull",
    "",
    "",
    "",
    "flown by a player",
    "not flown by a player",
    "come and gone",
    "lost",
    "withdrawn",
    "carried away",
    "in region",
    "gone from region",
    "near",
    "not near",
    "",
    "unloaded",
    "",
    "delivered",
    "",
    "said",
    "not identified",
    "identified",
    "not said",
};

// By the switch at 0x4d3480.
constexpr std::array<const char *, 19> kAmounts = {
    "all of",
    "75% of",
    "half of",
    "25% of",
    "one of",
    "all but one of",
    "the special craft of",
    "all but the special craft of",
    "none of",
    "none of",
    "all come of",
    "75% come of",
    "half come of",
    "25% come of",
    "one come of",
    "all but one come of",
    "66% of",
    "33% of",
    "each of",
};

// What an order does, by the plan it starts (0x5a4740).
constexpr std::array<const char *, 65> kCommands = {
    "stay",
    "fly home",
    "fly",
    "fly, evading",
    "rendezvous",
    "disabled",
    "wait to be boarded",
    "attack",
    "attack escorts",
    "protect",
    "escort",
    "disable",
    "board to give",
    "board to take",
    "exchange",
    "board to capture",
    "board to destroy",
    "pick up",
    "drop off",
    "wait",
    "wait",
    "starship: fly",
    "starship: wait for return",
    "starship: wait for launch",
    "starship: protect",
    "starship: protect",
    "starship: attack",
    "starship: disable",
    "starship: stay",
    "starship: leave",
    "",
    "board",
    "board to repair",
    "",
    "",
    "",
    "self-destruct",
    "ram",
    "orbit",
    "release",
    "deliver",
    "",
    "attack",
    "back up",
    "disabled",
    "repair itself",
    "change sides",
    "give itself up",
    "",
    "use the buoy",
    "leave",
    "",
    "transfer cargo",
    "inspect",
    "",
    "",
    "",
    "park",
    "",
    "start its orders over",
    "",
    "work on",
    "",
    "follow",
    "home in on",
};

template<size_t N>
std::string named(const std::array<const char *, N> &names, int n, const char *what) {
    if (n >= 0 && size_t(n) < N && names[size_t(n)][0] != 0)
        return names[size_t(n)];
    return what + (" " + std::to_string(n));
}

std::string numbered(const char *what, int n) {
    return what + (" " + std::to_string(n));
}

// What a trigger or an order is about, by the switch at 0x4d3570.
std::string subject(const Mission &m, int kind, int n, const CraftNames &craft) {
    auto group = [&] {
        if (size_t(n) >= m.groups.size())
            return numbered("group", n);
        const Mission::Group &g = m.groups[size_t(n)];
        return g.name.empty() ? numbered("group", n) : g.name;
    };
    // A type is one less than the craft's number.
    auto type = [&] {
        const auto it = craft.find(n + 1);
        return it == craft.end() ? numbered("craft", n + 1) : it->second;
    };
    auto side = [&] {
        const size_t own = 2; // the game's own sides come before the mission's
        const bool given = size_t(n) >= own && size_t(n) - own < m.sides.size() && !m.sides[size_t(n) - own].empty();
        return given ? m.sides[size_t(n) - own] : numbered("side", n);
    };
    auto team = [&] {
        const bool given = size_t(n) < m.teams.size() && !m.teams[size_t(n)].empty();
        return given ? "team " + m.teams[size_t(n)] : numbered("team", n);
    };
    switch (kind) {
    case 1:
        return group();
    case 2:
        return type();
    case 3:
        return numbered("class", n);
    case 4:
        return numbered("family", n);
    case 5:
        return side();
    case 6:
        return "those ordered to " + named(kCommands, n, "do");
    case 7:
        return numbered("those flown as", n);
    case 8:
        return numbered("global group", n);
    case 9:
        return numbered("skill", n);
    case 10:
        return numbered("status", n);
    case 11:
        return "everyone";
    case 12:
        return team();
    case 13:
        return numbered("player", n + 1);
    case 15:
        return "all but " + group();
    case 16:
        return "all but " + type();
    case 17:
        return numbered("all but class", n);
    case 18:
        return numbered("all but family", n);
    case 19:
        return "all but " + side();
    case 20:
        return numbered("all but global group", n);
    case 21:
        return "all but " + team();
    case 23:
        return numbered("global unit", n);
    case 24:
        return numbered("all but global unit", n);
    case 25:
        return numbered("those carrying cargo", n);
    case 26:
        return numbered("those without cargo", n);
    case 27:
        return numbered("message", n);
    default:
        return numbered("kind", kind) + numbered(",", n);
    }
}

// Two names or conditions, of which an empty one is left out.
std::string both(const std::string &first, const std::string &second, bool either) {
    if (first.empty() || second.empty())
        return first.empty() ? second : first;
    return first + (either ? " or " : " and ") + second;
}

// The same of two conditions, where one that's always so is empty.
std::string joined(const std::string &first, const std::string &second, bool either) {
    const std::string never = kConditions[kNever];
    if (first == never || second == never) {
        if (!either)
            return never;
        return first == never ? second : first;
    }
    if (either && (first.empty() || second.empty()))
        return {};
    return both(first, second, either);
}

} // namespace

std::string describe(const Mission &mission, const Mission::Trigger &t, const CraftNames &craft) {
    constexpr int kMessage = 27;
    constexpr int kInRegion = 47;
    constexpr int kLeftRegion = 48;
    constexpr int kNear = 49;
    constexpr int kNotNear = 50;
    const std::string condition = named(kConditions, t.condition, "condition");
    if (t.condition == 0 || t.condition == kNever)
        return condition;
    const std::string who = subject(mission, t.kind, t.target, craft);
    if (t.kind == kMessage)
        return who + " " + condition;
    // How near, instead of how many (0x4d31d9).
    if (t.condition == kNear || t.condition == kNotNear)
        return who + " " + condition + ", " + std::to_string(t.amount);
    std::string line = named(kAmounts, t.amount, "amount") + " " + who + " " + condition;
    if (t.condition == kInRegion || t.condition == kLeftRegion)
        line += " " + std::to_string(t.parameter + 1);
    return line;
}

std::string describe(const Mission &mission, const Mission::Triggers &t, const CraftNames &craft) {
    auto one = [&](const Mission::Trigger &trigger) {
        return trigger.condition == 0 ? std::string() : describe(mission, trigger, craft);
    };
    return joined(one(t.first), one(t.second), t.either);
}

std::string describe(const Mission &mission, const std::array<Mission::Triggers, 2> &pairs, bool either,
                     const CraftNames &craft) {
    return joined(describe(mission, pairs[0], craft), describe(mission, pairs[1], craft), either);
}

std::string describe(const Mission::Group::Goal &goal) {
    constexpr std::array<const char *, 4> kKinds = {"must be", "mustn't be", "a bonus if", "points if"};
    std::string line = kKinds[size_t(goal.kind)];
    line += ": " + named(kAmounts, goal.amount, "amount") + " it " + named(kConditions, goal.condition, "condition");
    if (goal.points)
        line += ", " + std::to_string(goal.points) + " points";
    return line;
}

std::string describe(const Mission &mission, const Mission::Order &order, const CraftNames &craft) {
    std::string line = named(kCommands, order.command, "command");
    const char *join = " ";
    auto one = [&](const Mission::Order::Target &t) {
        return t.kind ? subject(mission, t.kind, t.number, craft) : std::string();
    };
    for (const Mission::Order::Targets &t : order.targets)
        if (const std::string who = both(one(t.first), one(t.second), t.either); !who.empty()) {
            line += join + who;
            join = ", ";
        }
    return line;
}

} // namespace reluva::xwing
