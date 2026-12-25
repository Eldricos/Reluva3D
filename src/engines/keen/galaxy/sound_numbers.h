// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The sounds that both episodes' levels have, by number. See
// docs/engines/keen/formats/galaxy-audio.md.

namespace reluva::keen::galaxy::sound {

constexpr int kStep = 0;
constexpr int kOtherStep = 1;
constexpr int kJump = 2;
constexpr int kLand = 3;
constexpr int kShoot = 4;
constexpr int kPogo = 7;
constexpr int kPoints = 8;
constexpr int kAmmo = 9;
constexpr int kDrop = 10;
constexpr int kEnterLevel = 12;
constexpr int kLevelDone = 13;
constexpr int kNoWay = 14;
constexpr int kHitHead = 15;
constexpr int kExtraLife = 17;
constexpr int kOpenDoor = 18;
constexpr int kKey = 19;
constexpr int kFall = 20;
constexpr int kClick = 21; ///< A switch, or nothing to shoot with.
constexpr int kDie = 23;
constexpr int kShotHit = 25;
/** Episode 5's. */
///@{
constexpr int kKeycard = 55;
constexpr int kFuseHolds = 57;
///@}

} // namespace reluva::keen::galaxy::sound
