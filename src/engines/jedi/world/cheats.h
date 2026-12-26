// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/jedi/world/belongings.h"

namespace reluva::jedi {

/** The game's cheats, in the order it has them (0xe4d11). */
enum class Cheat : int {
    kMap = 1,
    kGoToMap,
    kClimb,
    kCharge,
    kNoHarm,
    kWeapons,
    kPlace,
    kInsect,
    kStill,
    kFirstMission, // and the others after it
    kFinish = kFirstMission + 14,
    kSupplies,
    kInventory,
    kAll,
};

/** What the game's cheats have turned on. It stays so in every mission till the game is left. */
struct Cheats {
    bool climbsAll = false; // however high a step is
    bool isInsect = false;  // the player is thin, and can crouch down to nearly nothing
    bool isStill = false;   // the enemies do nothing, and no object stops anyone
    bool showsPlace = false;
    /** What of the level the map shows. */
    enum class Map { kSeen, kAll, kAllLines };
    Map map = Map::kSeen;
};

/** What the cheats that give something give. */
///@{
/** Whole health, and full supplies for the weapons that the player has (0x29eb4). */
void giveSupplies(Belongings &carried);
/** Every weapon with its supplies, and what's worn (0x29ff8). */
void giveWeapons(Belongings &carried);
/** Every key, code and other thing to carry, but no weapon (0x29f70). */
void giveInventory(Belongings &carried);
///@}

} // namespace reluva::jedi
