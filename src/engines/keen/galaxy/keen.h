// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What Keen does in episodes 4 and 5's levels, and what they have done to him. See
// docs/engines/keen/systems/galaxy-keen.md.

#include "engines/keen/galaxy/world.h"

namespace reluva::keen::galaxy::keen_actions {

// His states' functions.

void stand(World &world, Object &keen);
/** On what moves: he doesn't wait. */
void standUp(World &world, Object &keen);
void read(World &world, Object &keen);
void lookUp(World &world, Object &keen);
void lookDown(World &world, Object &keen);
void walk(World &world, Object &keen);
void walkTo(World &world, Object &keen);
void useSwitch(World &world, Object &keen);
void useKey(World &world, Object &keen);
void stepIn(World &world, Object &keen);
void otherStepIn(World &world, Object &keen);
void enter(World &world, Object &keen);
void air(World &world, Object &keen);
void startPogo(World &world, Object &keen);
void pogo(World &world, Object &keen);
void pole(World &world, Object &keen);
void climbPole(World &world, Object &keen);
void slidePole(World &world, Object &keen);
void letGo(World &world, Object &keen);
void hang(World &world, Object &keen);
void climb1(World &world, Object &keen);
void climb2(World &world, Object &keen);
void climb3(World &world, Object &keen);
void climb4(World &world, Object &keen);
void shoot(World &world, Object &keen);
void die(World &world, Object &keen);
/** The holder of a key opening a door: a new object's. */
void openDoor(World &world, Object &holder);

// How they end a step.

void drawStanding(World &world, Object &keen);
void drawWalking(World &world, Object &keen);
void drawInAir(World &world, Object &keen);
void drawPogo(World &world, Object &keen);
void drawSliding(World &world, Object &keen);

} // namespace reluva::keen::galaxy::keen_actions

namespace reluva::keen::galaxy {

/** Puts him in a level. */
void spawnKeen(World &world, int x, int y, int facing);
/** Kills him, unless he's safe. */
void kill(World &world);
/** Has him go through the door he's at. */
void goThroughDoor(World &world, Object &keen);
/** What a wall and a ceiling do to him in the air. */
void stopInAir(World &world, Object &keen);
/** What tiles do to him, at each step. */
void touchTiles(World &world, Object &keen);
/** Has him pick up an item, by its number, which becomes what it was worth. */
void takeItem(World &world, Object &item);

/** His shots. */
///@{
void flyShot(World &world, Object &shot);
void drawShot(World &world, Object &shot);
/** Ends one where it hit. */
void burst(World &world, Object &shot);
///@}

} // namespace reluva::keen::galaxy
