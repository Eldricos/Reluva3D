// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Which of its files' sounds, sprites and tiles episode 1 uses for what. See
// docs/engines/keen/systems/vorticons-creatures.md.

#include <cstdint>

namespace reluva::keen::vorticons {

/** Its sounds, counted from 1. */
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

/** Its sprites: the first, where there are several in a row. */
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
constexpr int16_t kThawed = 31;
constexpr int16_t kMapRight = 32;
constexpr int16_t kMapDown = 36;
constexpr int16_t kMapLeft = 40;
constexpr int16_t kMapUp = 44;
constexpr int16_t kYorpLook = 48;
constexpr int16_t kYorpRight = 52;
constexpr int16_t kYorpLeft = 54;
constexpr int16_t kYorpStunned = 56;
constexpr int16_t kYorpDead = 58;
constexpr int16_t kGargLook = 60;
constexpr int16_t kGargRight = 64;
constexpr int16_t kGargLeft = 66;
constexpr int16_t kGargDead = 68;
constexpr int16_t kVorticonLeft = 70;
constexpr int16_t kVorticonRight = 74;
constexpr int16_t kVorticonLook = 78;
constexpr int16_t kVorticonJumpRight = 80;
constexpr int16_t kVorticonJumpLeft = 81;
constexpr int16_t kVorticonDead = 82;
constexpr int16_t kButlerRight = 88;
constexpr int16_t kButlerLeft = 92;
constexpr int16_t kButlerTurn = 96;
constexpr int16_t kTankRight = 98;
constexpr int16_t kTankLeft = 102;
constexpr int16_t kTankTurn = 106;
constexpr int16_t kShot = 108;
constexpr int16_t kTankShot = 109;
constexpr int16_t kBurstOne = 110;
constexpr int16_t kBurstOther = 111;
constexpr int16_t kIce = 112;
constexpr int16_t kIceBit = 113;
constexpr int16_t kChain = 114;
constexpr int16_t kShipRight = 115;
constexpr int16_t kShipLeft = 116;
// Over the ship, as Keen thinks of something.
constexpr int16_t kExclamation = 117;
constexpr int16_t kQuestion = 118;
} // namespace sprite

/** Its pictures. */
namespace picture {
constexpr int kTitle = 0;
constexpr int kMakers = 1;
constexpr int kHelpKey = 2;
constexpr int kHighScores = 3;
constexpr int kNames = 4;
constexpr int kScores = 5;
constexpr int kParts = 6;
constexpr int kGameOver = 7;
constexpr int kAn = 8;
constexpr int kPresentation = 9;
constexpr int kPublisher = 10;
constexpr int kWindowLit = 12;
constexpr int kWindowDark = 13;
constexpr int kOneMoment = 14;
constexpr int kOfA = 15;
constexpr int kProduct = 16;
constexpr int kMakersOnTitle = 17;
} // namespace picture

/** Its tiles, those that its own rules put down or look for. */
namespace tile {
// The map's, where a level was done: one tile, or four from the top left on.
constexpr uint16_t kDone = 0x4d;
constexpr uint16_t kBigDone = 0x4e;
constexpr uint16_t kNothing = 0x8f; ///< What's left where something was taken.
constexpr uint16_t kDark = 0x9b;
constexpr uint16_t kDoorway = 0xa0; ///< Drawn over Keen as he leaves.
constexpr uint16_t kBridge = 0x10e;
constexpr uint16_t kLightSwitch = 0x10f;
constexpr uint16_t kMissingPart = 0x141;     ///< Of Keen's ship: the first of four.
constexpr uint16_t kPart = 0x1c0;            ///< Likewise, found.
constexpr uint16_t kNothingInSecret = 0x114; ///< As kNothing, behind the tiles from kSecret on.
constexpr uint16_t kSecret = 0x131;
constexpr uint16_t kSpentPurple = 0x13b; ///< A statue that has spoken.
constexpr uint16_t kSpentBlue = 0x1b2;
constexpr uint16_t kEarthShaker = 0x1df;
constexpr uint16_t kSwitchOff = 0x1e0;
constexpr uint16_t kSwitchOn = 0x1ed;
// The stone over the last Vorticon: its left end; then its middle and its right end.
constexpr uint16_t kStoneTop = 0x1dc;
constexpr uint16_t kStoneBottom = 0x1e9;
} // namespace tile

} // namespace reluva::keen::vorticons
