// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Which of their files' sounds, sprites and tiles episodes 1 to 3 use for
// what, where all three are alike. What each has besides is in its folder.

#include <cstdint>

namespace reluva::keen::vorticons {

/** Sounds, counted from 1. No episode has all of these. */
namespace sound {
constexpr int kMapStep = 1;
constexpr int kMapBump = 2;
constexpr int kEnterLevel = 3;
constexpr int kStep = 4;
constexpr int kBump = 5;
constexpr int kJump = 6;
constexpr int kLand = 7;
constexpr int kDie = 8;
constexpr int kPoints = 9;
constexpr int kItem = 10;
constexpr int kPart = 11;
constexpr int kShoot = 12;
constexpr int kExit = 15;
constexpr int kGameOver = 16;
constexpr int kHighScore = 17;
constexpr int kTeleport = 18;
constexpr int kIceBreaks = 19;
constexpr int kBumpHead = 21;
constexpr int kIceCannon = 23;
constexpr int kSwitch = 25;
constexpr int kFallOff = 27;
constexpr int kExtraLife = 28;
constexpr int kPushed = 29;
constexpr int kOtherStep = 30;
constexpr int kStun = 31;
constexpr int kKey = 32;
constexpr int kDoor = 33;
constexpr int kYorpDies = 34;
constexpr int kGargDies = 35;
constexpr int kNoShots = 36;
constexpr int kShotHits = 37;
constexpr int kTankShoots = 38;
constexpr int kVorticonDies = 39;
constexpr int kFreeze = 40;
constexpr int kLivesLeft = 41;
} // namespace sound

/** Keen's sprites: the first, where there are several in a row. */
namespace sprite {
constexpr int16_t kWalkRight = 0;
constexpr int16_t kWalkLeft = 4;
constexpr int16_t kCrouchRight = 8;
constexpr int16_t kJumpRight = 13;
constexpr int16_t kCrouchLeft = 14;
constexpr int16_t kJumpLeft = 19;
constexpr int16_t kShootRight = 20;
constexpr int16_t kShootLeft = 21;
constexpr int16_t kDead = 22;
constexpr int16_t kPogoRight = 24;
constexpr int16_t kPogoLeft = 26;
constexpr int16_t kFrozen = 28;
constexpr int16_t kMapRight = 32;
constexpr int16_t kMapDown = 36;
constexpr int16_t kMapLeft = 40;
constexpr int16_t kMapUp = 44;
} // namespace sprite

/** Pictures. The rest are elsewhere in each episode's files: Pictures in episode.h. */
namespace picture {
constexpr int kTitle = 0;
constexpr int kMakers = 1;
constexpr int kHelpKey = 2;
constexpr int kHighScores = 3;
constexpr int kNames = 4;
constexpr int kScores = 5;
} // namespace picture

/** What touching a tile does, by its TileInfo::behaviour (0x42ea). */
namespace behaviour {
constexpr int kKills = 1;
constexpr int kFirstDoor = 2;
constexpr int kLastDoor = 5;
constexpr int kFirstPoints = 6;
constexpr int kLastPoints = 10;
constexpr int kFirstPart = 11; ///< Of the ship in episode 1; nothing in the others.
constexpr int kLastPart = 14;
constexpr int kRaygun = 15;
constexpr int kPogoStick = 16;
constexpr int kExit = 17;
constexpr int kFirstKey = 18;
constexpr int kLastKey = 21;
constexpr int kStatue = 22;
constexpr int kSwitch = 23;
constexpr int kTeleporter = 24;
constexpr int kLightOrBridge = 25;
constexpr int kOtherSwitch = 26;

/** Whether it gives points. */
constexpr bool givesPoints(int number) {
    return number >= kFirstPoints && number <= kLastPoints;
}
} // namespace behaviour

/** Tiles, those that the rules put down or look for. */
namespace tile {
constexpr uint16_t kNothing = 0x8f; ///< What's left where something was taken.
constexpr uint16_t kBridge = 0x10e;
constexpr uint16_t kLightSwitch = 0x10f;
constexpr uint16_t kNothingInSecret = 0x114; ///< As kNothing, behind the tiles from kSecret on.
constexpr uint16_t kSecret = 0x131;
constexpr uint16_t kEarthShaker = 0x1df;
constexpr uint16_t kSwitchOff = 0x1e0;
constexpr uint16_t kSwitchOn = 0x1ed;
} // namespace tile

} // namespace reluva::keen::vorticons
