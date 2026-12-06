// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/botf/formats/buildings.h"
#include "engines/botf/formats/save_game.h"
#include "engines/botf/formats/ship_classes.h"

#include <vector>

// What a system can build, as the system screen's Build List and
// Shipbuilding tabs list it, by the rules worked out from their screenshots
// (docs/engines/botf/systems/system-screen.md, "The Build List tab").

namespace reluva::botf {

/** Something a system can build: a building, an upgrade of its buildings, or a ship. */
struct BuildChoice {
    const BuildingKind *building = nullptr;  // the building, or what an upgrade makes them
    const BuildingKind *upgrading = nullptr; // what an upgrade replaces, or null
    int count = 0;                           // how many an upgrade replaces
    const ShipClass *ship = nullptr;
    int cost = 0; // in industry
};

/**
 * The buildings and upgrades the system `system` (its number in systInfo)
 * of a saved game can build, in the Build List's order: the upgrades, the
 * main lines' buildings (food, industry, energy, intelligence, research),
 * then the others by name.
 */
std::vector<BuildChoice> buildableStructures(const SavedGame &game, int system, const Buildings &buildings);

/** The ship classes the system can build, by name; none without a shipyard. */
std::vector<BuildChoice> buildableShips(const SavedGame &game, int system, const Buildings &buildings,
                                        const ShipClasses &ships);

/**
 * The turns something costing `cost` takes with `industry` a turn, as the
 * lists show them: rounded up; 5 for what costs nothing (Martial Law).
 */
int buildTurns(int cost, int industry);

} // namespace reluva::botf
