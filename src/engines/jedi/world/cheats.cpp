// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/cheats.h"

#include <cstddef>

namespace reluva::jedi {

namespace {

void fill(Belongings &carried, Supply supply) {
    carried.set(supply, Belongings::kMost[size_t(supply)]);
}

} // namespace

void giveSupplies(Belongings &carried) {
    for (const Supply supply :
         {Supply::kHealth, Supply::kShields, Supply::kEnergy, Supply::kDetonators, Supply::kMines, Supply::kBattery})
        fill(carried, supply);
    if (carried.has(Thing::kRepeater) || carried.has(Thing::kFusionCutter) || carried.has(Thing::kConcussionRifle))
        fill(carried, Supply::kPower);
    if (carried.has(Thing::kMortar))
        fill(carried, Supply::kShells);
    if (carried.has(Thing::kCannon)) {
        fill(carried, Supply::kPlasma);
        fill(carried, Supply::kMissiles);
    }
}

void giveWeapons(Belongings &carried) {
    for (size_t i = 0; i < size_t(Thing::kRedKey); ++i)
        carried.things[i] = true;
    for (const Thing worn : {Thing::kGoggles, Thing::kCleats, Thing::kMask})
        carried.give(worn);
    carried.supplies = Belongings::kMost;
}

void giveInventory(Belongings &carried) {
    for (size_t i = size_t(Thing::kRedKey); i < carried.things.size(); ++i)
        carried.things[i] = true;
}

} // namespace reluva::jedi
