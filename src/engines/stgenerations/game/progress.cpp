// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stgenerations/game/progress.h"

#include "engines/stgenerations/game/campaign.h"
#include "engines/stgenerations/game/combat.h"
#include "engines/stgenerations/game/mission.h"

#include <algorithm>
#include <iterator>
#include <set>

namespace reluva::stgenerations {

namespace {

using Value = std::optional<int64_t>;

struct Fact {
    const char *name;
    Value (*value)(const Progress &p);
};

// Location types, and combats as Campaign counts them.
constexpr int kEnterprise = 13;
constexpr int kLastCombat = Campaign::kFirstCombat + 9;
constexpr int kFirstRoaming = Campaign::kFirstCombat + 13;
constexpr int kLastRoaming = Campaign::kFirstCombat + 24;

// 0 not played, 1 lost, 2 won.
template<int Type>
Value missionResult(const Progress &p) {
    return p.campaign.getWon().count(Type) ? 2 : p.campaign.getLost().count(Type) ? 1 : 0;
}

int64_t countBetween(const std::set<int> &numbers, int first, int last) {
    return std::distance(numbers.lower_bound(first), numbers.upper_bound(last));
}

int64_t countCombats(const std::set<int> &numbers) {
    return std::distance(numbers.lower_bound(Campaign::kFirstCombat), numbers.end());
}

Value ending(const Progress &p) {
    const std::set<int> &won = p.campaign.getWon();
    if (won.count(kLastCombat))
        return 3;
    if (!won.count(kEnterprise))
        return 0;
    // The mission leaves a clue when Picard didn't reach the escape pods.
    return p.campaign.hasClue() ? 1 : 2;
}

// AMARGOS1's script, by its launcher's panel (0x4072): the target chosen, 1 the Enterprise, 2 nothing, 3 the
// star, 4 to 6 its planets; and whether the probe has gone.
constexpr int kProbeTarget = 5;
constexpr int kProbeLaunched = 11;

Value probe(const Progress &p) {
    if (!p.mission || p.folder != "AMARGOS1")
        return std::nullopt;
    const ScriptVM &vm = p.mission->getVM();
    if (!vm.getGlobal(kProbeLaunched))
        return 0;
    switch (vm.getGlobal(kProbeTarget)) {
    case 1:
        return 3;
    case 2:
        return 4;
    case 3:
        return 1;
    default:
        return 2;
    }
}

// AMARGOS1's 0xe004 counts them as they're beamed up, to the seventh and last.
Value survivors(const Progress &p) {
    constexpr uint16_t kCounter = 0xe004;
    if (!p.mission || p.folder != "AMARGOS1")
        return std::nullopt;
    const ScriptVM &vm = p.mission->getVM();
    const int index = vm.findInstance(kCounter);
    if (index < 0 || vm.getInstance(index).locals.empty())
        return 0;
    return vm.getInstance(index).locals[0];
}

// ANTILIOS counts Soran's stores of trilithium shot (0x2090 to 0x2093) in a global.
Value trilithium(const Progress &p) {
    constexpr int kDestroyed = 40;
    if (!p.mission || p.folder != "ANTILIOS")
        return std::nullopt;
    return p.mission->getVM().getGlobal(kDestroyed);
}

constexpr Fact kFacts[] = {
    {"story.ending", ending},
    {"story.stars-lost", [](const Progress &p) { return Value(p.campaign.getDestroyed().size()); }},
    {"story.difficulty",
     [](const Progress &p) {
         return p.campaign.getEasiestDifficulty() < 0 ? std::nullopt : Value(p.campaign.getEasiestDifficulty());
     }},

    {"missions.amargosa", missionResult<1>},
    {"missions.arvada", missionResult<2>},
    {"missions.halee", missionResult<3>},
    {"missions.qurash", missionResult<5>},
    {"missions.antilios", missionResult<6>},
    {"missions.bersus", missionResult<7>},
    {"missions.galorndon-core", missionResult<9>},
    {"missions.epsion", missionResult<10>},
    {"missions.veridian", missionResult<12>},
    {"missions.enterprise", missionResult<kEnterprise>},
    {"missions.amargosa-return", missionResult<14>},
    {"missions.galorndon-core-return", missionResult<15>},

    {"mission.accomplished",
     [](const Progress &p) { return p.mission ? Value(p.mission->isAccomplished()) : std::nullopt; }},
    {"mission.health", [](const Progress &p) { return p.mission ? Value(p.mission->getHealth()) : std::nullopt; }},
    {"amargosa.probe", probe},
    {"amargosa.survivors", survivors},
    {"antilios.trilithium-destroyed", trilithium},

    {"battles.won", [](const Progress &p) { return Value(countCombats(p.campaign.getWon())); }},
    {"battles.lost", [](const Progress &p) { return Value(countCombats(p.campaign.getLost())); }},
    {"battles.patrols-won",
     [](const Progress &p) { return Value(countBetween(p.campaign.getWon(), kFirstRoaming, kLastRoaming)); }},
    {"battle.result",
     [](const Progress &p) { return p.combat ? Value(int64_t(p.combat->getResult())) : std::nullopt; }},
    {"battle.systems-damaged",
     [](const Progress &p) { return p.combat ? Value(p.combat->getDamagedSystems()) : std::nullopt; }},
};

} // namespace

std::vector<std::string> progressFacts() {
    std::vector<std::string> names;
    for (const Fact &fact : kFacts)
        names.emplace_back(fact.name);
    return names;
}

std::optional<int64_t> progressFact(const Progress &progress, const std::string &name) {
    const auto fact = std::find_if(std::begin(kFacts), std::end(kFacts), [&](const Fact &f) { return f.name == name; });
    return fact == std::end(kFacts) ? std::nullopt : fact->value(progress);
}

} // namespace reluva::stgenerations
