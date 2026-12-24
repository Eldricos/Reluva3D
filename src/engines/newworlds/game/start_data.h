// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/newworlds/game/economy.h"

#include <string_view>
#include <vector>

namespace reluva::newworlds {

// What the game's executable says each mission starts with
// (docs/engines/newworlds/systems/starts.md#starting-colonies), for the three player
// sides: the buildings and vehicles it places, and the starting stock.

// An object type, by the game's id: a building (by Reluva's building id,
// "construction-yard") or a vehicle (by its panel name, "GROUND SCOUT"),
// its model ("geo/fed/fcy.geo"; empty if none is known), and a vehicle's
// pace (the game's path steps a tick, each a movement node, 1024 units:
// world.h kPaceSpeed).
struct ObjectType {
    int id;
    bool building;
    const char *name;
    const char *model;
    float pace;
};
const ObjectType *objectType(int id);

struct StartPlacement {
    const char *mission; // "F1", "J3", "C4"
    char side;           // 'F', 'K', 'R'
    int type;            // an ObjectType id
    // map position: eighths of a block, row first
    int a;
    int b;
};
// A mission's placements for a side (empty if it has none).
std::vector<StartPlacement> startPlacements(std::string_view mission, char side);
// The empty cargo pods a mission starts with on the ground, outside any
// colony: J4's "Captured Colony" and "Wrecked Colony" (types 19, 60 and
// 79, each race's pod, constructed with no cargo). They are scenery: nothing
// takes them in.
struct StartPod {
    const char *mission;
    char side; // whose pod model
    // map position, as StartPlacement's
    int a;
    int b;
};
std::vector<StartPod> startPods(std::string_view mission);
// A mission's starting stock for a side; false if it isn't given.
bool startStock(std::string_view mission, char side, Stock &out);

} // namespace reluva::newworlds
