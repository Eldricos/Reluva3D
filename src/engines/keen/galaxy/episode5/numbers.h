// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episode 5's numbers for kinds of things and for its own sounds.

#include <cstdint>

namespace reluva::keen::galaxy::episode5 {

/** What Object::kind has, besides what both episodes do. */
namespace kind {
constexpr int16_t kEnemyShot = 4;
constexpr int16_t kItem = 5;
constexpr int16_t kPlatform = 6;
constexpr int16_t kStunned = 7;
constexpr int16_t kFlag = 8;
constexpr int16_t kSparky = 9; ///< Shelleys too.
constexpr int16_t kMine = 10;
constexpr int16_t kSlicestar = 11;
constexpr int16_t kRoboRed = 12;
constexpr int16_t kSpirogrip = 13;
constexpr int16_t kAmpton = 14;
constexpr int16_t kGun = 15;
constexpr int16_t kVolteFace = 16;
constexpr int16_t kSpindred = 18;
constexpr int16_t kMaster = 19;
constexpr int16_t kShikadi = 20;
constexpr int16_t kShockshund = 21;
constexpr int16_t kSphereful = 22;
constexpr int16_t kKorath = 23;
constexpr int16_t kEffect = 24;  ///< Flashes over a door or a fuse.
constexpr int16_t kMachine = 25; ///< The one that a mine has to blow up.
} // namespace kind

/** Its sounds, by their numbers in AUDIO.CK5. */
namespace sound {
constexpr int kMineBursts = 5;
constexpr int kSlicestarTurns = 6;
constexpr int kBounceUp = 0x10;
constexpr int kSpirogripLands = 0x1b;
constexpr int kSpindredBounces = 0x1c;
constexpr int kEnemyShoots = 0x1d;
constexpr int kEnemyShotHits = 0x1e;
constexpr int kAmptonSteps = 0x1f;
constexpr int kAmptonStepsAgain = 0x20;
constexpr int kAmptonStunned = 0x21;
constexpr int kShelleyBreaks = 0x24;
constexpr int kBounceDown = 0x25;
constexpr int kMasterShoots = 0x26;
constexpr int kMasterVanishes = 0x27;
constexpr int kPoleSparks = 0x28;
constexpr int kTeleport = 0x29;
constexpr int kBark = 0x2a;
constexpr int kBarkHits = 0x2d;
constexpr int kFuseBreaks = 0x34;
constexpr int kGalaxyBursts = 0x35;
constexpr int kGalaxyFlashes = 0x36;
constexpr int kSparkyCharges = 0x3a;
constexpr int kSpherefulBounces = 0x3b;
constexpr int kFillHolder = 0x3c;
constexpr int kSpirogripFlies = 0x3d;
constexpr int kElevator = 0x3f;
} // namespace sound

/** The level with the machine whose end is the game's: only a mine breaks its fuses. */
constexpr int kLastLevel = 12;
/** The base that's no use to anybody, but has a fuse all the same. */
constexpr int kBaseLevel = 13;

} // namespace reluva::keen::galaxy::episode5
