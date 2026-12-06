// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/botf/formats/buildings.h"
#include "engines/botf/formats/planet_populations.h"
#include "engines/botf/formats/save_game.h"

#include <array>

// What a system makes a turn, by the rules worked out from the system
// screen's figures (docs/engines/botf/systems/system-screen.md, "Production").

namespace reluva::botf {

/** The lines of work a system's people man, in the system screen's order. */
enum class WorkLine { kFood, kIndustry, kEnergy, kIntelligence, kResearch };
/** How many lines of work there are. */
constexpr int kWorkLines = 5;

/** A line of work in a system: its buildings, how many are manned, and what they make. */
struct LineOfWork {
    const BuildingKind *kind = nullptr; // the line's buildings, or null where it has none
    int built = 0;
    int manned = 0;
    int output = 0; // a turn's, the buildings'
};

/** What a system makes and uses a turn, as its screen shows it. */
struct SystemProduction {
    std::array<LineOfWork, kWorkLines> lines; // by WorkLine
    int industry = 0;                         // all the system's: the least it makes, with no factories, included
    int foodEaten = 0;                        // one for each of its people
    int energyUsed = 0;                       // by its buildings switched on
    int credits = 0;
    /** The planets' bonuses to the food and energy buildings' output, in percent. */
    ///@{
    int foodBonus = 0;
    int energyBonus = 0;
    ///@}
    /** Its workers, a tenth of its people, and how many of them man no building. */
    ///@{
    int workers = 0;
    int idle = 0;
    ///@}
};

/** `base` given `percent` more, rounded up, as the game's figures are. */
int withBonus(int base, int percent);

/**
 * What the system `system` (its number in systInfo) of a saved game makes:
 * what the last turn worked out, as the save holds it; before the first
 * turn has passed, when the save holds none, worked out by the rules seen
 * on the first turn's screens.
 */
SystemProduction systemProduction(const SavedGame &game, int system, const Buildings &buildings,
                                  const PlanetBonuses &bonuses);

} // namespace reluva::botf
