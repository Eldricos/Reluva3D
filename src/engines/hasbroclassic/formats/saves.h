// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::hasbroclassic {

/** One of the nine card games, by its number. */
struct CardGame {
    const char *name;
    const char *saveEnding; // its saved games' file ending
};

/** The card games in the program's own order (0x5afd68). */
const std::vector<CardGame> &cardGames();

/**
 * What a saved game says of itself, before the game's own data:
 * docs/engines/hasbroclassic/games/classiccard/formats/sav.md.
 */
struct SavedGame {
    std::string player; // whose it is: the file is named after them
    int game = 0;       // in cardGames()
    int variation = 0;
    int players = 0; // at the table, those the computer plays among them
    int level = 0;
};

/** Reads a saved game's file; an error if it isn't one of the card games', whole. */
Error readSavedGame(const std::vector<uint8_t> &file, SavedGame &out);

/**
 * Reads the names of those who have signed in from Player_Card9.dat, in
 * its order: docs/engines/hasbroclassic/games/classiccard/formats/dat.md.
 */
Error readPlayers(const std::vector<uint8_t> &file, std::vector<std::string> &names);

/** How a player has done in one variation of a game, as High Scores shows it. */
struct Results {
    std::string player;
    int game = 0; // in cardGames()
    int variation = 0;
    int played = 0; // to the end
    int won = 0;
    int hardestBeaten = -1; // the level; -1: none
};

/** Reads from Player_Card9.dat what each player has finished a game of. */
Error readResults(const std::vector<uint8_t> &file, std::vector<Results> &results);

/** Where `name` is in `names`, whatever its case, as the program compares them (0x560f5a); -1 if it isn't. */
int findPlayer(const std::vector<std::string> &names, std::string_view name);

} // namespace reluva::hasbroclassic
