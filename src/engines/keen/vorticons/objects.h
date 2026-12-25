// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What's in a level of episodes 1 to 3 besides its tiles. See
// docs/engines/keen/systems/vorticons-steps.md.

#include <cstdint>

namespace reluva::keen::vorticons {

/** Places and speeds are in this many parts of a tile, 256 to a pixel. */
constexpr int kTile = 4096;
constexpr int kPixel = 256;

/** The tile a place is in, along either way. */
constexpr int tileOf(int32_t place) {
    return place >> 12;
}

/** What an object is, as the program numbers them: others tell it by this. */
enum class Kind : int16_t {
    kNone = 0, ///< A free place in the list.
    kKeen = 1,
    kYorp = 2,
    kGarg = 3,
    kVorticon = 4,
    kButler = 5, ///< The robot that pushes.
    kTank = 6,   ///< The robot that shoots.
    kChain = 8,  ///< What holds up the stone over the last Vorticon.
    kShot = 10,  ///< Keen's.
    kTankShot = 11,
    kIceBit = 12,
    kBurst = 13, ///< A shot that has hit something, in its first step.
    kSpent = 14, ///< What's left of a shot or a creature, which nothing touches.
    kIce = 15,
};

/** What an object does at each step. */
enum class Action : uint8_t {
    kNothing,
    // Keen.
    kWalk,
    kCrouch, ///< Before a jump.
    kAir,
    kShoot,
    kPogoAir,
    kPogoGround,
    kFrozen,
    kLeave, ///< Out through the exit's door.
    kDie,
    // Shots, and what's left of things.
    kFly,
    kBurst,
    kFall, ///< A dying creature, its pictures going on.
    kLie,
    // Episode 1's creatures.
    kYorpWalk,
    kYorpLook,
    kYorpStunned,
    kGargWalk,
    kGargLook,
    kVorticonWalk,
    kVorticonJump,
    kVorticonLook,
    kButlerWalk,
    kButlerTurn,
    kTankLand, ///< Until it first stands on the ground.
    kTankWalk,
    kTankTurn,
    kTankShoot,
    kIceFly,
    kIceBitFly,
    kVanish,
};

/** What an object does when it touches another. */
enum class Contact : uint8_t {
    kNothing,
    kKeen,
    kShot,
    kTankShot,
    // Episode 1's creatures.
    kYorp,
    kGarg,
    kVorticon,
    kButler,
    kTank,
    kChain,
    kIce,
};

/** The sides of an object that met a wall. */
enum Side : unsigned { kLeftSide = 1, kBottomSide = 2, kRightSide = 4, kTopSide = 8 };

/** The part of an object that touches things, its far edges in it. */
struct Box {
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;
};

/** Something that moves. Its numbers are as wide as the program's, which some of them go round. */
struct Object {
    Kind kind = Kind::kNone;
    bool awake = false; ///< It does nothing until it's near the view.
    int32_t x = 0;      ///< Its picture's left, as `y` its top.
    int32_t y = 0;
    Box box;
    int16_t moveX = 0; ///< How far it goes in this step.
    int16_t moveY = 0;
    int16_t speedX = 0; ///< For each tick.
    int16_t speedY = 0;
    int16_t hits = 0;         ///< How many more it takes.
    int16_t firstPicture = 0; ///< Of those its action goes through.
    int16_t picture = 0;
    int16_t time = 0;  ///< In its action, in ticks unless that says otherwise.
    int16_t own = 0;   ///< Its action's: a speed it goes on with, or a count.
    int16_t next = 0;  ///< The speed it goes on with after its action.
    int16_t stood = 0; ///< How many steps it has something under it that isn't a tile.
    Action action = Action::kNothing;
    Contact contact = Contact::kNothing;
};

/** What a thing is. */
enum class ThingKind : int16_t {
    kNone = 0, ///< A free place in the list.
    kDoor = 1,
    kBridge = 2,
    kIceCannon = 3,
    kStone = 4,  ///< The one that falls on the last Vorticon.
    kBorder = 5, ///< Colours going round the screen.
};

/** What a thing does at each step. */
enum class ThingAction : uint8_t { kNothing, kOpen, kExtend, kWithdraw, kThrow, kDrop, kFlash };

/** Something of a level that changes its tiles, or comes from one. */
struct Thing {
    ThingKind kind = ThingKind::kNone;
    // In tiles, but a door's: kTile to a tile.
    int32_t x = 0;
    int32_t y = 0;
    int16_t time = 0; ///< In ticks; the direction of an ice cannon.
    /**
     * A door's tiles: the lowest, the one over it, and the top one of the
     * two that slide. A bridge's direction, the tile it's over and its
     * length. When a cannon or a stone last did something.
     */
    int16_t own[3] = {};
    ThingAction action = ThingAction::kNothing;
};

} // namespace reluva::keen::vorticons
