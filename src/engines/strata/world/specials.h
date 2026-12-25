// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/world/level.h"

#include <span>
#include <string_view>

namespace reluva::strata {

/** How a wall's special is set off. */
enum class Trigger {
    kNone,       // always on (a scrolling texture)
    kWalkOnce,   // the player crossing the wall, the first time
    kWalkRepeat, // the player crossing it, every time
    kUseOnce,    // the player pressing Use at it, the first time (a switch)
    kUseRepeat,  // pressing Use at it, every time
    kShoot,      // a shot hitting it
};

/** What a wall's special does. */
enum class Action {
    kNone,
    kDoor,       // open the door, wait, close it
    kDoorOpen,   // open the door for good
    kDoorClose,  // close the door
    kLift,       // lower the floor to the lowest beside it, wait, raise it again
    kFloorRaise, // raise the floor to the next higher one beside it
    kFloorLower, // lower the floor to the lowest beside it
    kCrusher,    // the ceiling goes down to the floor and up again, for good, hurting what's under it
    kLightsOn,   // the light up to the brightest beside it
    kLightsOff,  // the light down to the darkest beside it
    kTeleport,   // the player (or monster) to the teleport destination with the wall's tag
    kExit,       // end the map
    kSecretExit, // end the map, to its secret next one
    kMessage,    // show the map's message number tag
    kScroll,     // the wall's textures move sideways, for good
};

/** Which key a special asks for. */
enum class KeyColor { kNone, kRed, kBlue, kYellow };

/**
 * A kind of special a wall can have: how it's set off and what it does.
 * Doors and lifts with tag 0 act on the sector behind the wall (the one
 * across the opening from the player).
 */
struct LineSpecial {
    int id;
    const char *name;  // in map files
    const char *label; // in the editor
    Trigger trigger;
    Action action;
    KeyColor key = KeyColor::kNone;
};

/** Every kind of wall special, by id from 1 (0 is none). */
std::span<const LineSpecial> lineSpecials();
/** The special with this id, or nullptr (0 and unknown ids). */
const LineSpecial *lineSpecial(int id);
/** The id of the special named `name` in map files, 0 if there's none. */
int lineSpecialId(std::string_view name);

/** The name of a light effect in map files and the editor, and back. */
///@{
const char *lightFxName(LightFx fx);
LightFx lightFxFromName(std::string_view name);
///@}

} // namespace reluva::strata
