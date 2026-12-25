// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the creatures of episodes 4 and 5 have in common.

#include "engines/keen/galaxy/world.h"

namespace reluva::keen::galaxy {

/** A new object of a kind, at a place; one that a level starts with is given its state after this. */
Object &addAt(World &world, int16_t kind, Layer layer, int x, int y);
/** The same for one that's gone once it's out of the view's reach. */
Object &addPassing(World &world, int16_t kind, Layer layer, int x, int y);
/** One way or the other, by chance. */
int16_t eitherWay(World &world);
/** The way to Keen: right only if he's past the object's place. */
int16_t wayToKeen(const World &world, const Object &object);

/** Whether a creature walks into a wall. */
bool atWall(const Object &object);
/** Has one turn round and take a few steps before it thinks again; `back` is how far it goes back first. */
void turnBack(World &world, Object &object, int back);
/** Ends a shot, and leaves a creature lying in a state with stars over it. */
void stun(World &world, Object &creature, Object &shot, uint16_t state);

/** What states' functions do: Actions and Contacts. */
namespace creature_actions {

/** Falls, going on sideways as fast as it does. */
void fallAndGo(World &world, Object &object);
/** The same, half as fast. */
void fallSlowlyAndGo(World &world, Object &object);
/** Goes on as fast as it does, both ways. */
void goOn(World &world, Object &object);
/** Has it drawn although it stays as it is. */
void showAgain(World &world, Object &object);

/** Kills Keen. */
void hurt(World &world, Object &object, Object &other);

/** Walks: turns round at walls and where the ground ends. */
void drawWalker(World &world, Object &object);
/** The same, further from the edge, and at slopes and such too. */
void drawCarefulWalker(World &world, Object &object);
/** Lies down once it lands, with stars over it. */
void drawStunned(World &world, Object &object);
/** Flies until it hits something. */
void drawMissile(World &world, Object &object);

} // namespace creature_actions

} // namespace reluva::keen::galaxy
