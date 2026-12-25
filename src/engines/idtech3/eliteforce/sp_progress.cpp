// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/eliteforce/sp_progress.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace reluva::idtech3::eliteforce {

namespace {

// The story's levels in the order they are played, numbered from 1.
constexpr const char *kStory[] = {
    "borg1",   "borg2",   "holodeck", "voy1",   "voy2",   "voy3",   "voy4",   "voy5",      "stasis1",
    "stasis2", "stasis3", "voy6",     "voy7",   "voy8",   "scav1",  "scav2",  "scav3",     "scav3b",
    "scav4",   "scav5",   "scavboss", "voy9",   "borg3",  "borg4",  "borg5",  "borg6",     "voy13",
    "voy14",   "voy15",   "dn1",      "dn2",    "dn3",    "dn4",    "dn5",    "dn6",       "dn8",
    "voy16",   "voy17",   "forge1",   "forge2", "forge3", "forge4", "forge5", "forgeboss", "voy20"};

// Every objective is a pair of numbers, whether it's shown and how it
// stands (0 open, 1 done, 2 failed), the story's and then the tour's
// (0x200a5af0; the names' table at 0x200d1ba0, 1.1's at 0x200cc248).
constexpr int32_t kStoryObjectives = 0x2ac;
constexpr int32_t kTourObjectives = 0xaa4;
constexpr int kDone = 1;

struct Objective {
    const char *fact;
    int number;
};
constexpr Objective kStoryFacts[] = {{"hirogen", 0}, {"foster", 1},      {"odell", 2},     {"csatlos", 3},
                                     {"imod", 6},    {"harvesters", 58}, {"isodesium", 71}};
constexpr Objective kTourFacts[] = {
    {"tour-holodeck", 2}, {"tour-transporter", 4}, {"tour-deck-15", 5}, {"tour-astrometrics", 6}, {"tour-codes", 7},
    {"tour-shuttle", 8},  {"tour-done", 38},       {"warlord", 34},     {"proton", 35},           {"seven", 37}};
constexpr int kFirstFigure = 11;
constexpr int kFigures = 9;
// Its other hidden things. The Heretic II and Soldier of Fortune boxes
// (30, 31) aren't among them: nothing in the game marks them found.
constexpr int kSecrets[] = {21, 22, 23, 24, 25, 26, 27, 28, 29, 32, 33};

// The firing range's three programs, by how many enemies each has. All
// three mark the first one's objective done.
constexpr std::pair<const char *, int> kRanges[] = {
    {"_holodeck_highnoon", 15}, {"_holodeck_camelot", 20}, {"_holodeck_temple", 25}};
constexpr int kRangeObjective = 16;

int32_t standing(const SpProgress::Source &source, int32_t objectives, int number) {
    return source.player(objectives + 8 * number + 4);
}

template<size_t N>
const Objective *find(const Objective (&objectives)[N], std::string_view name) {
    const auto it =
        std::find_if(std::begin(objectives), std::end(objectives), [&](const Objective &o) { return name == o.fact; });
    return it == std::end(objectives) ? nullptr : it;
}

} // namespace

const std::vector<std::string> &SpProgress::facts() {
    static const std::vector<std::string> kFacts = [] {
        std::vector<std::string> names = {"level", "skill", "range", "brig", "credits", "tour-figures", "tour-secrets"};
        for (const Objective &o : kStoryFacts)
            names.emplace_back(o.fact);
        for (const Objective &o : kTourFacts)
            names.emplace_back(o.fact);
        return names;
    }();
    return kFacts;
}

std::optional<int64_t> SpProgress::fact(const Source &source, std::string_view name) {
    const bool tour = source.expansion && source.cvars->integer("cg_virtualvoyager") != 0;
    if (name == "brig")
        return source.map == "_brig";
    if (name == "credits")
        return source.credits;
    if (name == "skill")
        return source.cvars->integer("g_spskill");
    if (name == "level") {
        const auto it = std::find(std::begin(kStory), std::end(kStory), source.map);
        if (tour || it == std::end(kStory))
            return std::nullopt;
        return it - std::begin(kStory) + 1;
    }
    if (name == "range") {
        for (const auto &[map, enemies] : kRanges)
            if (source.map == map)
                return standing(source, kStoryObjectives, kRangeObjective) == kDone ? enemies : 0;
        return std::nullopt;
    }
    if (const Objective *o = find(kStoryFacts, name))
        return tour ? std::nullopt : std::optional<int64_t>(standing(source, kStoryObjectives, o->number));
    if (!tour)
        return std::nullopt;
    if (const Objective *o = find(kTourFacts, name))
        return standing(source, kTourObjectives, o->number);
    int64_t found = 0;
    if (name == "tour-figures") {
        for (int i = 0; i < kFigures; ++i)
            found += standing(source, kTourObjectives, kFirstFigure + i) == kDone;
        return found;
    }
    if (name == "tour-secrets") {
        // (Any but 0: some are given another number as the tour is done,
        // 0x200a5a80.)
        for (const int number : kSecrets)
            found += standing(source, kTourObjectives, number) != 0;
        return found;
    }
    return std::nullopt;
}

void keepRulesFair(CvarStore &cvars, bool underway) {
    struct Rule {
        const char *name;
        const char *value;
        bool saved = false; // kept with saved games
    };
    // As the game registers them.
    static constexpr Rule kRules[] = {{"sv_cheats", "0"},
                                      {"g_gravity", "800", true},
                                      {"g_speed", "250"},
                                      {"g_knockback", "1000"},
                                      {"g_inactivity", "0"},
                                      {"timescale", "1"},
                                      {"developer", ""},
                                      {"com_buildscript", "0"},
                                      {"d_break", "0"},
                                      {"d_noroam", "0"},
                                      {"d_npc", ""},
                                      {"d_npcai", "0"},
                                      {"d_npcaiming", "0"},
                                      {"d_npcfreeze", "0"},
                                      {"g_debugMove", "0"},
                                      {"g_debugDamage", "0"},
                                      {"g_debugalloc", "0"},
                                      {"g_ICARUSDebug", "0"},
                                      {"fx_freeze", "0"},
                                      {"cg_thirdPerson", "0"},
                                      {"cg_thirdPersonRange", "40"},
                                      {"cg_thirdPersonAngle", "0"}};
    for (const Rule &rule : kRules)
        if (!underway || !rule.saved)
            cvars.set(rule.name, rule.value, true);
}

} // namespace reluva::idtech3::eliteforce
