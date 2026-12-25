// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episode 5's map: see docs/engines/keen/games/keen5/systems/map.md.

#include "engines/keen/galaxy/episode.h"

#include <span>

namespace reluva::keen::galaxy::episode5 {

/** Puts Keen on it, or where he was. */
void addOnMap(World &world, int x, int y);
/** Puts him where a level's other door comes out, if he has gone through it. */
void addBeyond(World &world, int x, int y);
/** Whether he's on its lower part, the moon. */
bool isBelow(const World &world);
/** Has it as the levels done leave it: their marks gone, flags up, and the elevators that go. */
void startMap(World &world);
/** Has him take the elevator or the teleporter he comes to. */
void touchMap(World &world, Object &keen);

/** The states' functions on it. */
std::span<const Function<Action>> mapActions();

} // namespace reluva::keen::galaxy::episode5
