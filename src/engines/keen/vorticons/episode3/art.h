// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Which of its files' sprites, pictures and tiles episode 3 alone uses for
// what. See docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/art.h"

namespace reluva::keen::vorticons::episode3 {

/** Its sounds. */
namespace sound {
using namespace vorticons::sound;
constexpr int kPickUp = 26; ///< By the sea monster.
constexpr int kFoob = 34;
constexpr int kAnkh = 42;
constexpr int kWave = 43;
constexpr int kMortimer = 44;
constexpr int kArmLifts = 45;
} // namespace sound

/** Its sprites: the first, where there are several in a row. */
namespace sprite {
using namespace vorticons::sprite;
constexpr int16_t kThawed = 30;
constexpr int16_t kMapRight = 31;
constexpr int16_t kMapDown = 35;
constexpr int16_t kYouth = 47; ///< As World::actYouth has them.
constexpr int16_t kFireLeft = 57;
constexpr int16_t kFireRight = 59;
constexpr int16_t kAnkh = 61;     ///< Round Keen, while it lasts.
constexpr int16_t kVorticon = 63; ///< As World::actVorticon has them.
constexpr int16_t kAwarded = 67;  ///< The Vorticon at the end.
constexpr int16_t kNinjaLeft = 77;
constexpr int16_t kNinjaRight = 79;
constexpr int16_t kNinjaJumpLeft = 81;
constexpr int16_t kNinjaJumpRight = 82;
constexpr int16_t kNinjaDead = 83;
constexpr int16_t kMotherLeft = 85;
constexpr int16_t kMotherRight = 87;
constexpr int16_t kMotherFireLeft = 89;
constexpr int16_t kMotherFireRight = 90;
constexpr int16_t kMotherDead = 91;
constexpr int16_t kFoobLeft = 93;
constexpr int16_t kFoobRight = 95;
constexpr int16_t kFoobScared = 97;
constexpr int16_t kFoobDead = 99;
constexpr int16_t kShot = 102;
constexpr int16_t kCannonRight = 103;
constexpr int16_t kCannonDown = 104;
constexpr int16_t kBurstOne = 105;
constexpr int16_t kBurstOther = 106;
constexpr int16_t kPlatform = 107;
constexpr int16_t kBall = 109;
constexpr int16_t kJack = 110;
constexpr int16_t kSpark = 114;
constexpr int16_t kMeepRight = 118;
constexpr int16_t kMeepLeft = 120;
constexpr int16_t kMeepSingRight = 122;
constexpr int16_t kMeepSingLeft = 123;
constexpr int16_t kMeepDead = 124;
constexpr int16_t kWaveRight = 126;
constexpr int16_t kWaveLeft = 128;
constexpr int16_t kSeaMonster = 130;         ///< Two for each way that it's seen from.
constexpr int16_t kSeaMonsterWithKeen = 138; ///< The same.
constexpr int16_t kHeart = 146;              ///< Of Mortimer's machine.
constexpr int16_t kLast = 147;
} // namespace sprite

/** Its pictures. */
namespace picture {
using namespace vorticons::picture;
} // namespace picture

/** Its tiles, those that its own rules put down or look for. */
namespace tile {
using namespace vorticons::tile;
constexpr uint16_t kBigDone = 0x34;
constexpr uint16_t kDone = 0x38;
constexpr uint16_t kTeleporting = 0x82; ///< The first of four.
constexpr uint16_t kTeleporter = 0x86;
constexpr uint16_t kKeyCard = 0xd9; ///< The first of four, as they are in the status window.
constexpr uint16_t kPistol = 0xd8;
constexpr uint16_t kAnkh = 0xd6;
constexpr uint16_t kDoorwayTop = 0x101; ///< Drawn over Keen as he leaves; what's after it is kDoorwaySide.
constexpr uint16_t kDoorwaySide = 0xf6;
// At the end: someone in the crowd, and that one's camera going off.
constexpr uint16_t kCameraLeft = 0x3a;
constexpr uint16_t kNoCameraLeft = 0x48;
constexpr uint16_t kCameraRight = 0x3c;
constexpr uint16_t kNoCameraRight = 0x3d;
// Mortimer's machine.
constexpr uint16_t kAir = 0xa9;  ///< Where it isn't.
constexpr uint16_t kRod = 0x255; ///< What its limbs hang from.
constexpr uint16_t kLegTop = 0x26a;
constexpr uint16_t kLegMiddle = 0x26c;
constexpr uint16_t kLegFoot = 0x26b;
constexpr uint16_t kArmLeft = 0x26d;
constexpr uint16_t kArmRight = 0x26e;
constexpr uint16_t kArmMiddle = 0x26f;
constexpr uint16_t kLegGround = 0x1d7; ///< What a leg stops at.
constexpr uint16_t kArmGround = 0x1ae; ///< What an arm stops at.
} // namespace tile

/** What touching a tile does here, besides what behaviour in the shared art.h has. */
namespace behaviour {
using namespace vorticons::behaviour;
constexpr int kAnkh = 27;
constexpr int kOneShot = 28;
} // namespace behaviour

} // namespace reluva::keen::vorticons::episode3
