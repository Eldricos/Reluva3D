// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Which of its files' sprites, pictures and tiles episode 2 alone uses for
// what. See docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/art.h"

namespace reluva::keen::vorticons::episode2 {

/** Its sounds. */
namespace sound {
using namespace vorticons::sound;
constexpr int kExplosion = 42;
} // namespace sound

/** Its sprites: the first, where there are several in a row. */
namespace sprite {
using namespace vorticons::sprite;
constexpr int16_t kThawed = 31;
constexpr int16_t kYouth = 48; ///< As World::actYouth has them.
// Of the earth's end.
constexpr int16_t kBeam = 58;
constexpr int16_t kBlast = 60;
constexpr int16_t kCloud = 64;
constexpr int16_t kRing = 68;
constexpr int16_t kMothership = 72;
constexpr int16_t kVorticon = 74; ///< As World::actVorticon has them.
constexpr int16_t kEliteLeft = 88;
constexpr int16_t kEliteRight = 92;
constexpr int16_t kEliteShootLeft = 96;
constexpr int16_t kEliteShootRight = 97;
constexpr int16_t kEliteJumpRight = 98;
constexpr int16_t kEliteJumpLeft = 99;
constexpr int16_t kEliteDead = 100;
// A scrub's, by which way it goes.
constexpr int16_t kScrubLeft = 102;
constexpr int16_t kScrubUp = 104;
constexpr int16_t kScrubRight = 106;
constexpr int16_t kScrubDown = 108;
constexpr int16_t kScrubDead = 110;
constexpr int16_t kGuardRight = 112;
constexpr int16_t kGuardLeft = 116;
constexpr int16_t kGuardTurn = 120;
constexpr int16_t kShot = 122;
constexpr int16_t kEnemyShot = 123;
constexpr int16_t kBurstOne = 124;
constexpr int16_t kBurstOther = 125;
constexpr int16_t kPlatform = 126;
constexpr int16_t kSpark = 128;
constexpr int16_t kShip = 132;
} // namespace sprite

/** Its pictures. */
namespace picture {
using namespace vorticons::picture;
constexpr int kCities = 6;
} // namespace picture

/** Its tiles, those that its own rules put down or look for. */
namespace tile {
using namespace vorticons::tile;
// The map's, where a level was done: one tile, or four from the top left on.
constexpr uint16_t kDone = 0x4d;
constexpr uint16_t kBigDone = 0x4e;
constexpr uint16_t kSpace = 0x9b;   ///< Where the earth was.
constexpr uint16_t kDoorway = 0xa0; ///< Drawn over Keen as he leaves.
// What's left of the Vorticons' weapon: around its spark, in what held that, and of the rest.
constexpr uint16_t kBrokenTop = 0x222; ///< The first of three.
constexpr uint16_t kBrokenSwitch = 0x1fa;
constexpr uint16_t kBrokenSide = 0x1ec;
constexpr uint16_t kBrokenStem = 0x1f9;
constexpr uint16_t kBrokenBarrel = 0x225;
constexpr uint16_t kBrokenEnd = 0x215;
constexpr uint16_t kLast = 688;
} // namespace tile

} // namespace reluva::keen::vorticons::episode2
