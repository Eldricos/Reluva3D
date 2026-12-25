// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episode 4's numbers for kinds of things and for its own sounds.

#include <cstdint>

namespace reluva::keen::galaxy::episode4 {

/** What Object::kind has, besides what both episodes do. */
namespace kind {
constexpr int16_t kItem = 4;
constexpr int16_t kSlug = 5;
constexpr int16_t kCouncilMember = 6;
constexpr int16_t kEgg = 8;
constexpr int16_t kMushroom = 9;
constexpr int16_t kArachnut = 10;
constexpr int16_t kSkypest = 11;
constexpr int16_t kWormouth = 12;
constexpr int16_t kThundercloud = 13;
constexpr int16_t kBerkeloid = 14;
constexpr int16_t kBounder = 15;
constexpr int16_t kInchworm = 16;
constexpr int16_t kFoot = 17;
constexpr int16_t kLick = 18;
constexpr int16_t kMimrock = 19;
constexpr int16_t kPlatform = 20;
constexpr int16_t kDopefish = 21;
constexpr int16_t kSchoolfish = 22;
constexpr int16_t kSprite = 23;
constexpr int16_t kPrincess = 24;
constexpr int16_t kLightning = 25;
constexpr int16_t kTreasureEater = 26;
constexpr int16_t kEagle = 27;
constexpr int16_t kWetsuit = 30;
constexpr int16_t kMissile = 31;
constexpr int16_t kMine = 32;
constexpr int16_t kStunned = 33;
constexpr int16_t kFlag = 34;
} // namespace kind

/** Its sounds, by their numbers in AUDIO.CK4. */
namespace sound {
constexpr int kSwimmerStroke = 0x1a;
constexpr int kOtherStroke = 0x1b;
constexpr int kWormouth = 5;
constexpr int kMimrock = 0x0f;
constexpr int kHighBounce = 0x10;
constexpr int kSkypestSquashed = 0x16;
constexpr int kEaten = 0x17;
constexpr int kLowBounce = 0x1c;
constexpr int kItemEaten = 0x1d;
constexpr int kEaterVanishes = 0x1e;
constexpr int kRescue = 0x1f;
constexpr int kLick = 0x20;
constexpr int kBerkeloid = 0x21;
constexpr int kBubble = 0x24;
constexpr int kMine = 0x25;
constexpr int kSpriteShot = 0x26;
constexpr int kLightning = 0x27;
constexpr int kFire = 0x28;
constexpr int kDart = 0x29;
constexpr int kBurp = 0x2a;
constexpr int kFlagFlies = 0x2b;
constexpr int kFlagLands = 0x2c;
constexpr int kFound = 0x2d;
constexpr int kSlug = 0x2e;
} // namespace sound

/** The level that Keen swims in, and the one with the inchworms' foot. */
constexpr int kWaterLevel = 17;

/** The song of the council, which has no level of its own. */
constexpr int kCouncilSong = 5;

} // namespace reluva::keen::galaxy::episode4
