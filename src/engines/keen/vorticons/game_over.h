// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::vorticons {

struct Game;

/** The end of a game, over whatever was shown last: a place in the high scores, if the player has one, then those. */
void showGameOver(Game &game);

} // namespace reluva::keen::vorticons
