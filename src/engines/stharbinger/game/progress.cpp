// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stharbinger/game/progress.h"

#include "engines/stharbinger/game/arcade.h"

#include <algorithm>

namespace reluva::stharbinger {

namespace {

struct StoryFact {
    const char *name;
    std::vector<std::string> variables;
    int64_t (*value)(const std::vector<int32_t> &values); // in the variables' order
};

int64_t sum(const std::vector<int32_t> &values) {
    int64_t total = 0;
    for (int32_t v : values)
        total += v;
    return total;
}

// The scripts that set each variable are listed in
// docs/engines/stharbinger/systems/achievements.md.
const std::vector<StoryFact> &storyFacts() {
    static const std::vector<StoryFact> kFacts = {
        {"puzzle.runabout", {"puz01"}, [](const auto &v) { return int64_t(v[0] == 4); }},
        // kdpuz1 is 3 only from the solution to the next talks with Dax; kddaxsolv says she solved it.
        {"puzzle.cipher",
         {"kdpuz1", "kddaxsolv"},
         [](const auto &v) { return v[1] ? int64_t(2) : int64_t(v[0] == 3); }},
        {"logs.leads", {"skdevices", "skclarlog", "skrefrac", "sktriscan"}, sum},
        {"simulator.retries", {"holoreps"}, sum},
        {"puzzle.transporter", {"transpuz"}, sum},
        {"story.kira-safe", {"skbeam"}, [](const auto &v) { return int64_t(v[0] == 2); }},
        {"citadel.drone-hit", {"dronedead"}, [](const auto &v) { return int64_t(v[0] != 0); }},
        {"citadel.power", {"mpoweron"}, sum},
        {"puzzle.gate", {"mdrsolve"}, sum},
        {"citadel.tactical-gone", {"havikdead"}, sum},
        {"citadel.control-restored", {"krsyrheal"}, sum},
        {"story.left-citadel", {"planetdun"}, sum},
    };
    return kFacts;
}

struct Fight {
    const char *fact;
    int type;
    int after; // the fight it goes straight on from, -1: none
};

const Fight kFights[] = {
    {"fight.simulator", 0x04, -1}, {"fight.simulator-2", 0x1A, 0x04}, {"fight.station", 0x05, -1},
    {"fight.harbinger", 0x19, -1}, {"fight.harbinger-2", 0x1F, 0x19}, {"fight.citadel", 0x06, -1},
    {"fight.nemesis", 0x1B, -1},   {"fight.nemesis-2", 0x1E, 0x1B},
};

} // namespace

std::vector<std::string> Progress::facts() {
    std::vector<std::string> names;
    for (const StoryFact &f : storyFacts())
        names.push_back(f.name);
    for (const Fight &f : kFights)
        names.push_back(f.fact);
    names.insert(names.end(), {"fight.damage", "fight.difficulty", "story.epilogue"});
    return names;
}

std::vector<std::string> Progress::variables() {
    std::vector<std::string> names;
    for (const StoryFact &f : storyFacts())
        names.insert(names.end(), f.variables.begin(), f.variables.end());
    return names;
}

std::optional<int64_t> Progress::fact(const std::string &name, const VariableReader &variable) const {
    for (const StoryFact &f : storyFacts()) {
        if (name != f.name)
            continue;
        std::vector<int32_t> values;
        for (const std::string &v : f.variables)
            values.push_back(variable(v));
        return f.value(values);
    }
    for (const Fight &f : kFights) {
        if (name != f.fact)
            continue;
        const auto it = _outcomes.find(f.type);
        return it == _outcomes.end() ? kFightNotOver : it->second;
    }
    if (name == "story.epilogue")
        return _epilogue;
    if (_fight < 0)
        return std::nullopt;
    if (name == "fight.damage")
        return _damage;
    if (name == "fight.difficulty")
        return _difficulty;
    return std::nullopt;
}

void Progress::clear() {
    *this = Progress();
}

void Progress::fightStarted(int type, int difficulty) {
    const auto *fight =
        std::find_if(std::begin(kFights), std::end(kFights), [type](const Fight &f) { return f.type == type; });
    const bool goesOn = fight != std::end(kFights) && fight->after >= 0 && fight->after == _fight;
    // The menu can be opened between the two parts, and the difficulty changed.
    _difficulty = goesOn ? std::min(_difficulty, difficulty) : difficulty;
    if (!goesOn)
        _damage = 0;
    _fight = type;
    _outcomes[type] = kFightNotOver;
}

void Progress::fightDamaged(int damage) {
    _damage = std::max(_damage, std::min(damage, 100));
}

void Progress::fightEnded(int result) {
    switch (result) {
    case kArcadeSurvived:
        _outcomes[_fight] = kFightSurvived;
        break;
    case kArcadeWon:
        _outcomes[_fight] = kFightWon;
        break;
    case kArcadeKilled:
    case kArcadeDoorIntact:
        _outcomes[_fight] = kFightLost;
        break;
    default: // its video is missing: it wasn't fought
        break;
    }
}

} // namespace reluva::stharbinger
