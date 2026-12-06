// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/botf/game/production.h"

#include <algorithm>

namespace reluva::botf {

namespace {

// Each line's buildings by their output's wording in edifbnft.bst, and its
// workers' place in systInfo's workers (industry, energy, food, research,
// intelligence), in WorkLine's order.
constexpr int kOutputTypes[kWorkLines] = {0, 13, 2, 10, 7};
constexpr int kWorkerSlots[kWorkLines] = {2, 0, 1, 4, 3};
constexpr int kPeoplePerWorker = 10;
// The first turn's rules, from Sol's and Xerxes' screens: food, industry
// and energy get 4%, and the planets' bonuses 5% a step, rounded up; the
// other lines get nothing; a system makes 5 industry at least.
constexpr int kBasePercent = 4;
constexpr int kPercentPerStep = 5;
constexpr int kLeastIndustry = 5;

int withBonus(int base, int percent) {
    return (base * (100 + percent) + 99) / 100;
}

} // namespace

SystemProduction systemProduction(const SavedGame &game, int system, const Buildings &buildings,
                                  const PlanetBonuses &bonuses) {
    SystemProduction p;
    if (system < 0 || size_t(system) >= game.galaxy.systems.size())
        return p;
    const SavedSystem &s = game.galaxy.systems[size_t(system)];
    const int race = std::clamp(s.controllingRace, 0, 5);
    for (int l = 0; l < kWorkLines; ++l) {
        LineOfWork &line = p.lines[size_t(l)];
        for (const SavedBuildings &b : s.buildings) {
            const BuildingKind *kind = buildings.find(b.building);
            if (kind && kind->outputType == kOutputTypes[l] && b.count > 0) {
                line.kind = kind;
                line.built = b.count;
                break;
            }
        }
        line.manned = std::min(line.built, s.workers[size_t(kWorkerSlots[l])] / kPeoplePerWorker);
        if (line.kind)
            line.output = line.manned * line.kind->output[size_t(race)];
    }
    p.foodEaten = s.population;
    p.workers = s.population / kPeoplePerWorker;
    int manned = 0;
    for (const LineOfWork &line : p.lines)
        manned += line.manned;
    p.idle = std::max(0, p.workers - manned);
    for (const SavedBuildings &b : s.buildings)
        if (const BuildingKind *kind = buildings.find(b.building))
            p.energyUsed += b.powered * kind->energyCost;
    // A save from after a turn has the turn's own figures.
    const bool worked = game.summary.turn > 0;
    if (worked) {
        p.lines[size_t(WorkLine::kFood)].output = s.food;
        // Xerxes' 5 industry, with no factories, isn't its row's.
        p.industry = s.industry;
        if (p.lines[size_t(WorkLine::kIndustry)].manned > 0)
            p.lines[size_t(WorkLine::kIndustry)].output = s.industry;
        p.lines[size_t(WorkLine::kEnergy)].output = s.energy;
        p.lines[size_t(WorkLine::kIntelligence)].output = s.intelligence;
        p.lines[size_t(WorkLine::kResearch)].output = s.research;
        p.energyUsed = s.energyUsed;
        p.credits = s.taxes;
        return p;
    }
    int foodSteps = 0;
    int energySteps = 0;
    for (const SavedPlanet &planet : s.planets) {
        const int steps =
            bonuses.bonus(planet.type, planet.size, bonusLevel(planet.foodBonus), bonusLevel(planet.energyBonus));
        (PlanetBonuses::energyBonus(planet.type) ? energySteps : foodSteps) += steps;
    }
    int &food = p.lines[size_t(WorkLine::kFood)].output;
    int &industry = p.lines[size_t(WorkLine::kIndustry)].output;
    int &energy = p.lines[size_t(WorkLine::kEnergy)].output;
    food = withBonus(food, kBasePercent + kPercentPerStep * foodSteps);
    industry = withBonus(industry, kBasePercent);
    p.industry = std::max(kLeastIndustry, industry);
    energy = withBonus(energy, kBasePercent + kPercentPerStep * energySteps);
    // On the first turn an empire holds one system, whose credits are all
    // the empire's.
    if (s.controllingRace >= 0 && s.controllingRace < int(game.empires.size()))
        p.credits = game.empires[size_t(s.controllingRace)].creditsPerTurn;
    return p;
}

} // namespace reluva::botf
