// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Episodes 4 and 5's pages of text. See
// docs/engines/keen/systems/galaxy-title.md#help.

namespace reluva::keen::galaxy {

struct Game;

/** Has the player choose what to read about, and read it, until they're done. */
void showHelp(Game &game);
/** Goes through what's told once the game is won, a key at a time. */
void showEnding(Game &game);

} // namespace reluva::keen::galaxy
