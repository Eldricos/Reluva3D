// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What moves by itself in episode 5: see
// docs/engines/keen/games/keen5/systems/creatures.md.

#include "engines/keen/galaxy/episode.h"

#include <span>

namespace reluva::keen::galaxy::episode5 {

/** Creatures, each put in the level at a tile. */
///@{
void addSparky(World &world, int x, int y);
void addAmpton(World &world, int x, int y);
void addShelley(World &world, int x, int y);
void addKorath(World &world, int x, int y);
void addShikadi(World &world, int x, int y);
void addShockshund(World &world, int x, int y);
void addMaster(World &world, int x, int y);
/** One that goes to and fro. @param way Up, right, down or left, from 0. */
void addSlicestar(World &world, int x, int y, int way);
/** One that flies aslant. */
void addBouncingSlicestar(World &world, int x, int y);
/** One that follows a track. */
void addVolteFace(World &world, int x, int y);
void addMine(World &world, int x, int y);
void addRoboRed(World &world, int x, int y);
void addSpirogrip(World &world, int x, int y);
void addSpindred(World &world, int x, int y);
void addSphereful(World &world, int x, int y);
///@}

/** Has one leave a shot that goes on by itself; none if it would be in a wall. */
Object *shootFrom(World &world, int x, int y, uint16_t state);
/** Has Keen's shot leave one lying, thrown up a little. */
void knockDown(World &world, Object &creature, Object &shot, uint16_t state);
/** Whether something a creature shot has hit a wall or the ground. */
bool hitsAnything(const Object &object);

/** Their states' functions. */
///@{
std::span<const Function<Action>> walkerActions();
std::span<const Function<Contact>> walkerContacts();
std::span<const Function<Action>> shikadiActions();
std::span<const Function<Contact>> shikadiContacts();
std::span<const Function<Action>> machineActions();
std::span<const Function<Contact>> machineContacts();
std::span<const Function<Action>> flierActions();
std::span<const Function<Contact>> flierContacts();
///@}

} // namespace reluva::keen::galaxy::episode5
