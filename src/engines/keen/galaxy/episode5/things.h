// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What's in episode 5's levels besides creatures: see
// docs/engines/keen/games/keen5/systems/creatures.md.

#include "engines/keen/galaxy/episode.h"

#include <span>

namespace reluva::keen::galaxy::episode5 {

/** Things, each put in the level at a tile. */
///@{
/** A platform that goes to and fro. @param way Up, right, down or left, from 0. */
void addPlatform(World &world, int x, int y, int way);
/** The same, too small for more than Keen. */
void addSmallPlatform(World &world, int x, int y, int way);
/** One that follows a track, which starts the way it's given. */
void addTrackPlatform(World &world, int x, int y, int way);
void addSmallTrackPlatform(World &world, int x, int y, int way);
/** One that stays. */
void addStillPlatform(World &world, int x, int y);
/** One that flees from Keen's jumps. */
void addFleeingPlatform(World &world, int x, int y);
/** Something in the wall that shoots. */
void addGun(World &world, int x, int y, int way);
/** A fuse to break, or on the last level the machine that they're in. */
void addFuse(World &world, int x, int y);
///@}

/** Has something follow its track, whose ways the info layer has: `speed` in a tick, its place `inset` from a tile's. */
void followTrack(World &world, Object &object, int speed, int inset);

/** Breaks the fuse that Keen has landed on. */
void breakFuse(World &world, const Object &keen);
/** Has a mine break the machine of the last level. */
void breakMachine(World &world, Object &machine);
/** Episode::openDoor: wide ones take the keycard, and common ones may be teleporters. */
bool openDoor(World &world, Object &keen, bool wide);

/** Their states' functions. */
std::span<const Function<Action>> thingActions();
std::span<const Function<Contact>> thingContacts();

} // namespace reluva::keen::galaxy::episode5
