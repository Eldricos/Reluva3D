// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Which of its files' sprites, pictures and tiles episode 1 alone uses for
// what. See docs/engines/keen/systems/vorticons-creatures.md.

#include "engines/keen/vorticons/art.h"

namespace reluva::keen::vorticons::episode1 {

/** Its sprites: the first, where there are several in a row. */
namespace sprite {
using namespace vorticons::sprite;
constexpr int16_t kThawed = 31;
constexpr int16_t kYorpLook = 48;
constexpr int16_t kYorpRight = 52;
constexpr int16_t kYorpLeft = 54;
constexpr int16_t kYorpStunned = 56;
constexpr int16_t kYorpDead = 58;
constexpr int16_t kGargLook = 60;
constexpr int16_t kGargRight = 64;
constexpr int16_t kGargLeft = 66;
constexpr int16_t kGargDead = 68;
constexpr int16_t kVorticon = 70; ///< As World::vorticonWalk has them.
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
using namespace vorticons::picture;
constexpr int kParts = 6;
constexpr int kWindowLit = 12;
constexpr int kWindowDark = 13;
} // namespace picture

/** Its tiles, those that its own rules put down or look for. */
namespace tile {
using namespace vorticons::tile;
// The map's, where a level was done: one tile, or four from the top left on.
constexpr uint16_t kDone = 0x4d;
constexpr uint16_t kBigDone = 0x4e;
constexpr uint16_t kDark = 0x9b;
constexpr uint16_t kDoorway = 0xa0;      ///< Drawn over Keen as he leaves.
constexpr uint16_t kMissingPart = 0x141; ///< Of Keen's ship: the first of four.
constexpr uint16_t kPart = 0x1c0;        ///< Likewise, found.
constexpr uint16_t kSpentPurple = 0x13b; ///< A statue that has spoken.
constexpr uint16_t kSpentBlue = 0x1b2;
// The stone over the last Vorticon: its left end; then its middle and its right end.
constexpr uint16_t kStoneTop = 0x1dc;
constexpr uint16_t kStoneBottom = 0x1e9;
constexpr uint16_t kLast = 610;
} // namespace tile

} // namespace reluva::keen::vorticons::episode1
