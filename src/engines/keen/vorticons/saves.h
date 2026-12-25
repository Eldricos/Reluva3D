// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files that episodes 1 to 3 write, in the original's own formats. See
// docs/engines/keen/formats/vorticons-saves.md.

#include "engines/keen/vorticons/scores.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::keen::vorticons {

struct Game;

/** A saved game's file, by the digit the player gives it, '1' to '9'. */
std::string saveName(int episode, char slot);

/** Where that file is: among Reluva's saves, or else beside the game, where the original leaves its own. */
std::optional<std::filesystem::path> findSave(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                              int episode, char slot);

/** Whether there's a game saved there, which may be one that loadGame() can't use. */
bool hasSave(const Game &game, char slot);
/** Saves the player's progress. False, once the player has been told why, if it can't be written. */
bool saveGame(Game &game, char slot);
/** Goes on from one; false if it isn't one of the game's. */
bool loadGame(Game &game, char slot);

/** The high scores: the game's own first ones if there's no file. */
Scores loadScores(const Game &game);
void saveScores(const Game &game, const Scores &scores);

/** What the player chose with F2 and F3 (CTLPANEL). */
///@{
void loadControls(Game &game);
void saveControls(const Game &game);
///@}

} // namespace reluva::keen::vorticons
