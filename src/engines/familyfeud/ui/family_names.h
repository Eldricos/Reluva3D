// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/formats/player_files.h"
#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/ui/stage.h"

#include <vector>

namespace reluva::familyfeud {

/**
 * Asks how many families play, and each one's name: typed, or picked from
 * the champions if there are any
 * (docs/engines/familyfeud/systems/champions.md).
 * @return How many play; the names are in `game`, unless the player has left.
 */
int askFamilies(Stage &stage, Game &game, const std::vector<Champion> &champions);

} // namespace reluva::familyfeud
