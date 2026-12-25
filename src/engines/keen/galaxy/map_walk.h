// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Keen on the map, as in both episodes: see docs/engines/keen/systems/galaxy-keen.md.

#include "engines/keen/galaxy/world.h"

namespace reluva::keen::galaxy {

/** What wayOf() gives for controls that point nowhere. */
constexpr int kNoWay = 8;
/** Which way the controls point, from up on round. */
int wayOf(const Controls &controls);

/** Has him stand as he does when the map starts. */
void standOnMap(World &world, Object &keen);
/** Opens the ways behind the levels done, and has `addFlag` put a flag at each that has a post for one. */
void clearDoneLevels(World &world, void (*addFlag)(World &world, int level, int x, int y));

/** What states' functions do. In Object::own is his way, his step, and how far he still has to go. */
namespace map_actions {

/** Keen's two on the map: until a direction's held, and as he goes. */
///@{
void stand(World &world, Object &keen);
void walk(World &world, Object &keen);
///@}

} // namespace map_actions

} // namespace reluva::keen::galaxy
