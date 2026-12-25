// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episode 4's map: see docs/engines/keen/games/keen4/systems/map.md.

#include "engines/keen/galaxy/episode.h"

#include <span>

namespace reluva::keen::galaxy::episode4 {

/** Puts Keen on it, or where he was. */
void addOnMap(World &world, int x, int y);
/** Has it as the levels done leave it: their marks gone, and flags up. */
void startMap(World &world);
/** What water does to him. */
void touchMap(World &world, Object &keen);

/** The states' functions on it. */
std::span<const Function<Action>> mapActions();

} // namespace reluva::keen::galaxy::episode4
