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

/** What an object is: others tell it by this. */
enum class Kind : uint8_t {
    kNone = 0, ///< A free place in the list.
    kKeen,
    kShot,      ///< Keen's.
    kEnemyShot, ///< Anyone else's.
    kBurst,     ///< A shot that has hit something, in its first step.
    kSpent,     ///< What's left of a shot or a creature, which nothing touches.
    kVorticon,
    kYouth,    ///< A small Vorticon that runs and jumps.
    kPlatform, ///< One that carries Keen.
    // Episode 1's.
    kYorp,
    kGarg,
    kButler, ///< The robot that pushes.
    kTank,   ///< The robot that shoots.
    kChain,  ///< What holds up the stone over the last Vorticon.
    kIceBit,
    kIce,
    // Episode 2's.
    kElite, ///< A Vorticon that shoots.
    kScrub, ///< What walks round everything, and carries Keen.
    kGuard, ///< The robot that shoots.
    kSpark, ///< What to shoot so that a city is saved; in episode 3, what keeps the machine up.
    // Episode 3's.
    kMother, ///< The Vorticon that breathes fire.
    kMeep,
    kWave, ///< What a meep sings.
    kNinja,
    kFoob,
    kBall,
    kJack,
    kHeart, ///< Of Mortimer's machine.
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
    kVanish,
    // Creatures of more than one episode.
    kVorticonWalk,
    kVorticonJump,
    kVorticonLook,
    kYouthWalk,
    kYouthJump,
    kPlatformFly,
    kPlatformWait,
    // Episode 1's.
    kYorpWalk,
    kYorpLook,
    kYorpStunned,
    kGargWalk,
    kGargLook,
    kButlerWalk,
    kButlerTurn,
    kTankLand, ///< Until it first stands on the ground.
    kTankWalk,
    kTankTurn,
    kTankShoot,
    kIceFly,
    kIceBitFly,
    // Episode 2's.
    kEliteWalk,
    kEliteJump,
    kEliteShoot,
    // The scrub's, by which way it goes: along the ground, up a wall, along a ceiling, down a wall.
    kScrubLeft,
    kScrubUp,
    kScrubRight,
    kScrubDown,
    kScrubFall,
    kGuardWalk,
    kGuardTurn,
    kGuardShoot,
    kSparkFly,
    // Episode 3's.
    kMotherWalk,
    kMotherShoot,
    kFireFly,
    kMeepWalk,
    kMeepSing,
    kWaveFly,
    kNinjaStand,
    kNinjaJump,
    kFoobWalk,
    kFoobScared,
    kFoobRun,
    kBallFly,
    kJackFly,
    kCannonFly,
    kHeartBeat,
};

/** What an object does when it touches another. */
enum class Contact : uint8_t {
    kNothing,
    kKeen,
    kShot,
    kEnemyShot,
    kVorticon,
    kYouth,
    // Episode 1's creatures.
    kYorp,
    kGarg,
    kButler,
    kTank,
    kChain,
    kIce,
    // Episode 2's.
    kElite,
    kScrub,
    kSpark,
    // Episode 3's.
    kMother,
    kMeep,
    kNinja,
    kFoob,
    kHeart,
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
enum class ThingKind : uint8_t {
    kNone = 0, ///< A free place in the list.
    kDoor,
    kBridge,
    kBorder, ///< Colours going round the screen.
    // Episode 1's.
    kIceCannon,
    kStone, ///< The one that falls on the last Vorticon.
    // Episode 2's.
    kWeapon, ///< The Vorticons', breaking up.
    // Episode 3's.
    kCannon,
    // Mortimer's machine.
    kLeg,
    kArm,
    kLegsEnd, ///< The legs, breaking up.
    kEnd,     ///< The rest, breaking up.
};

/** What a thing does at each step. */
enum class ThingAction : uint8_t {
    kNothing,
    kOpen,
    kExtend,
    kWithdraw,
    kFlash,
    // Episode 1's.
    kThrow,
    kDrop,
    // Episode 2's.
    kBreakUp,
    // Episode 3's.
    kShootRight,
    kShootDown,
    kStamp,
    kReach,
    kHold, ///< An arm that's down.
    kLoseLegs,
    kLoseRest,
};

/** Something of a level that changes its tiles, or comes from one. */
struct Thing {
    ThingKind kind = ThingKind::kNone;
    // In tiles, but a door's and a cannon's in episode 3: kTile to a tile.
    int32_t x = 0;
    int32_t y = 0;
    int16_t time = 0; ///< In ticks; the direction of an ice cannon; 1 for a leg or an arm that goes down, -1 for up.
    /**
     * A door's tiles: the lowest, the one over it, and the top one of the
     * two that slide. A bridge's direction, the tile it's over and its
     * length. When a cannon or a stone last did something. How many steps
     * the weapon has gone through. How long a leg or an arm has waited, and
     * a leg's time between two steps or an arm's side.
     */
    int16_t own[3] = {};
    ThingAction action = ThingAction::kNothing;
};

} // namespace reluva::keen::vorticons
