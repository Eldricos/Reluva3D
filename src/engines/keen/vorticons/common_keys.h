// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The keys that work anywhere in episodes 1 to 3: the status window, the function
// keys and the cheats. See docs/engines/keen/systems/vorticons-menus.md.

#include <string>

namespace reluva::keen::vorticons {

struct Game;

/** Does what the player's keys ask for in level `level`; true if that was a function key. */
bool commonKeys(Game &game, int level);
/** The same for the function keys and Escape alone. */
bool functionKey(Game &game, int level);

/** The window that Space opens. */
void showStatus(Game &game);

/** Shows the start of one of the long texts, as readText() does. */
void drawText(Game &game, const std::string &name, int top, int bottom);
/** One of the long texts, by its file's name, in a window between two rows; the player moves through it. */
void readText(Game &game, const std::string &name, int top, int bottom);

/** The map, as levels are numbered, and what's behind the title. */
///@{
constexpr int kMapLevel = 80;
constexpr int kTitleLevel = 90;
///@}

} // namespace reluva::keen::vorticons
