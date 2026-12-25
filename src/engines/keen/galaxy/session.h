// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A game of episode 4 or 5 from its start to its end. See
// docs/engines/keen/systems/galaxy-session.md.

namespace reluva::keen::galaxy {

struct Game;

/**
 * Plays the one that Game::request has, level after level, until it's lost,
 * won or left.
 * @param level Where a new one begins: 0 for the map, as it does for a player.
 */
void playGame(Game &game, int level = 0);
/** Whether the level is the lower part of a map that has two. */
bool isBelow(const Game &game);
/** Says which level comes, over what's shown, and goes to black. */
void enterLevel(Game &game);

} // namespace reluva::keen::galaxy
