// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::tpw {

/**
 * A saved game, in a file of Reluva's own (the game's `.TPWS` being its
 * memory written out, not worked out): whose it is, its name, the world
 * and the date, then the park's state and the screen's. See
 * docs/engines/tpw/games/simcoaster/formats/reluva-saves.md.
 */
struct SavedGame {
    std::string name;            // as the player named it
    std::string player;          // whose
    std::string world;           // its folder in Data: levels/science
    int mission = 0;             // the player's objective as it was saved, which the park's set up for
    uint32_t day = 0;            // its date, the park's day
    std::vector<uint8_t> park;   // Park::saveState()
    std::vector<uint8_t> screen; // ParkScreen::saveState()
};

/** A save in the folder, as its list shows it. */
struct SaveSlot {
    std::filesystem::path file;
    std::string name;
    uint32_t day = 0;
    std::string player; // whose
};

/** The folder of saved games, in the game's save folder. */
std::filesystem::path savesFolder(const std::filesystem::path &saveFolder);

/**
 * When a save was written, as the Save Game window lists it: "6.11.2025
 * 16:34", the day, month and year, then the local time.
 */
std::string writtenAt(const std::filesystem::path &file);

/** Writes a save, over any there. */
Error writeSave(const std::filesystem::path &file, const SavedGame &save);

/** Reads one; with `headerOnly`, all but its states. Fails on a file that isn't one, or is cut short. */
Error readSave(const std::filesystem::path &file, SavedGame &out, bool headerOnly = false);

/** A player's saves in the folder, newest first; every player's with `player` empty. */
std::vector<SaveSlot> listSaves(const std::filesystem::path &folder, const std::string &player);

/** When a save was written, in Unix seconds (UTC); 0 if that can't be read. */
int64_t writtenSeconds(const std::filesystem::path &file);

/** Deletes a save. */
Error deleteSave(const std::filesystem::path &file);

/** A file for a new save in the folder: the first `save<n>.rsv` not there. */
std::filesystem::path newSaveFile(const std::filesystem::path &folder);

/**
 * The folder of each player's parks as they left them, one a world, in
 * the game's save folder: saves of their own, apart from the player's,
 * which Load Game doesn't list. See
 * docs/engines/tpw/games/simcoaster/systems/players.md#a-park-kept-per-world.
 */
std::filesystem::path parksFolder(const std::filesystem::path &saveFolder);

/** A player's park kept in a world (its folder in Data), if there's one: its file; else empty. */
std::filesystem::path findPark(const std::filesystem::path &folder, const std::string &player,
                               const std::string &world);

/** Keeps a park as its player's in its world, over the one kept before. */
Error keepPark(const std::filesystem::path &folder, const SavedGame &park);

/** Deletes a player's parks kept: in a world, or with `world` empty, in every one. */
void forgetParks(const std::filesystem::path &folder, const std::string &player, const std::string &world = {});

} // namespace reluva::tpw
