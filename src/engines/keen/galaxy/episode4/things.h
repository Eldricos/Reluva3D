// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What moves in episode 4 without being alive.

#include "engines/keen/galaxy/episode.h"

#include <span>

namespace reluva::keen::galaxy::episode4 {

/** Things, each put in the level at a tile. */
///@{
void addItem(World &world, int x, int y, int number);
/** A platform that goes to and fro. @param way Up, right, down or left, from 0. */
void addPlatform(World &world, int x, int y, int way);
/** One that sinks under Keen. */
void addSinkingPlatform(World &world, int x, int y);
/** A mine that goes as a platform does. */
void addMine(World &world, int x, int y, int way);
/** Something in the wall that shoots darts. */
void addDartGun(World &world, int x, int y, int way);
/** A part of the desert that comes and goes. */
void addMirage(World &world, int x, int y);
void addWetsuit(World &world, int x, int y);
///@}

/** Their states' functions. */
///@{
std::span<const Function<Action>> thingActions();
std::span<const Function<Contact>> thingContacts();
///@}

} // namespace reluva::keen::galaxy::episode4
