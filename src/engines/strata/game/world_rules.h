// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The numbers play runs by, in map units and game ticks (1/60 s). They're
// Strata's own, tuned by playing; docs/engines/strata/systems/gameplay.md
// lists them.

namespace reluva::strata::rules {

constexpr float kOnFloor = -1e9f; // spawn()'s z for "on the floor (or for a hanging thing, the ceiling)"

constexpr float kPlayerRadius = 16;
constexpr float kPlayerHeight = 56;
constexpr int kHealthMax = 100;        // what health pickups and stations fill to; bonuses go past it
constexpr int kComebackTics = 30 * 60; // ticks before a deathmatch's item taken comes back: 30 seconds
constexpr int kRiseTics = 12 * 60;     // and a monster killed on Merciless: 12 seconds
constexpr int kLifeEvery = 40000;      // points to a life more
constexpr float kTurretTurn = 0.2f;    // radians a turret turns a step of its guard (8 ticks): 1.5 a second
constexpr float kDripReach = 24;       // a dripper's: how far to the side a player under it can be
constexpr int kMostLives = 9;
constexpr int kPackKinds = 8;           // kinds of thing in a pack
constexpr int kPackMost = 9;            // of each
constexpr int kScriptMost = 1000000000; // a script variable's, either way
constexpr int kMostScore = 999999999;
constexpr int kHelpPoints = 500;   // talking to one of the staff, the first time
constexpr int kHarmPoints = -1000; // killing one
constexpr float kViewHeight = 41;
constexpr float kCrouchHeight = 32;     // crouched, under an opening the player can't stand in
constexpr float kCrouchViewHeight = 23; // the eye, crouched
constexpr float kCrouchSpeed = 0.5f;    // of the walking or running speed
constexpr float kClimbSpeed = 2.5f;     // up or down a ladder, a tick: 150 units a second
constexpr float kLadderReach = 6;       // how far from a ladder a player's edge can be, still holding it
constexpr float kSwimSpeed = 0.6f;      // of the walking or running speed, in water
constexpr float kWaterSink = 0.03f;     // a tick, for a swimmer doing nothing: a fifth of a unit a tick at most
constexpr float kWaterDrag = 0.85f;     // of a swimmer's speed up or down kept a tick
constexpr float kSwimRise = 2.5f;       // how much quicker a swimmer goes up or down than along: 2.5 a tick, walking
constexpr int kAirTics = 20 * 60;       // the breath a player holds under water
constexpr int kAirBack = 4;             // ticks of it back a tick, above water
constexpr int kDrownDamage = 10;        // health a second, out of breath
constexpr int kMarksMost = 256;         // wall marks kept; the oldest goes to make room for the next
constexpr float kHoleRadius = 1.5f;     // a bullet's hole's, in map units
constexpr float kScorchMost = 48;       // the most a blast's scorch's radius is, in map units
constexpr float kDeadViewHeight = 8;
constexpr float kStepHeight = 24; // the highest step walked up
constexpr float kWalkSpeed = 4.5f;
constexpr float kRunSpeed = 8;
constexpr float kFriction = 0.944f;  // speed kept each tick on the floor
constexpr float kAirControl = 0.15f; // how much of a push works off the floor
constexpr float kGravity = 0.34f;
constexpr float kJumpSpeed = 5.4f; // about 43 units up
constexpr float kMaxBob = 4;
constexpr float kMaxPitch = 0.45f;
constexpr float kPitchSlope = 1.25f; // a pitch's shot slope, at the default field of view
constexpr float kUseRange = 64;
constexpr float kMeleeRange = 64;
constexpr float kHitscanRange = 4096;
constexpr int kSwitchTics = 20;
constexpr int kMessageTics = 4 * 60;
constexpr int kReactionTics = 20;
constexpr int kNoiseTics = 4 * 60; // how long a noise is heard after it's made, to wake a monster in its sector
constexpr float kShotReach = 2048; // how far a shot is heard, by the way through the openings
constexpr float kFistReach = 384;  // and a blow of the fists
constexpr int kBackpackAmmo[] = {10, 4, 20, 1};

constexpr float kDoorSpeed = 2;
constexpr int kDoorWait = 4 * 60;
constexpr float kLiftSpeed = 2.5f;
constexpr int kLiftWait = 3 * 60;
constexpr float kFloorSpeed = 1;
constexpr float kCrusherSpeed = 1;
constexpr float kScrollSpeed = 0.6f; // texels a tick
constexpr float kPushSpeed = 1;      // a push wall's: 60 units a second
constexpr int kSwitchBackTics = 60;

} // namespace reluva::strata::rules
