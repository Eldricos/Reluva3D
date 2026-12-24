// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/game/progress.h"

#include <vector>

namespace reluva::awe::motoe {

/** What Orient Express tells of the player's progress (docs/engines/awe/games/motoe/systems/achievements.md). */
std::vector<ProgressFact> progressFacts();

} // namespace reluva::awe::motoe
