// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/game/saved_game.h"
#include "engines/engine.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// The folder the games are saved in, each under a name the player chose.

namespace reluva::cluemd {

/** The name a game is saved under until the player chooses another. */
constexpr const char *kFirstSaveName = "CLUEGAME.CLU";
/** The longest name DOS allows: eight letters, a dot and three more. */
constexpr size_t kLongestSaveName = 12;

/** Whether a letter can be in a saved game's name, in upper case, the dot aside. */
bool isSaveNameLetter(char c);
/** Whether DOS allows a name, and it isn't one of its devices'. */
bool isSaveName(std::string_view name);

/** The names of the games saved in `folder` that can be gone on with, in order. */
std::vector<std::string> saveNames(const std::filesystem::path &folder, const Board &board);
/** Reads one, whatever the case of its name in the folder. */
Error loadSavedGame(const std::filesystem::path &folder, std::string_view name, const Board &board, SavedGame &out);
/** Writes one, over any of that name. */
Error storeSavedGame(const std::filesystem::path &folder, std::string_view name, const SavedGame &game);

/** What the launcher lists of a game in `dir` whose saved games are in `folder`. */
std::vector<SavedGameInfo> describeSavedGames(const std::filesystem::path &dir, const std::filesystem::path &folder);

} // namespace reluva::cluemd
