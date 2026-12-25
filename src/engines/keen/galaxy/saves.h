// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The files that episodes 4 and 5 write, in the original's own formats. See
// docs/engines/keen/formats/galaxy-saves.md.

#include "engines/keen/galaxy/objects.h"
#include "engines/keen/galaxy/progress.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace reluva::keen::galaxy {

struct Data;
struct Game;
struct World;

/** How many games can be kept. */
constexpr int kSlots = 6;

/** A level in the middle of being played. */
struct SavedGame {
    std::string name;
    Progress progress;
    std::array<std::vector<uint16_t>, 3> planes; ///< The level's layers, as Plane numbers them.
    std::vector<Object> objects;                 ///< In the list's order: Keen, the score box and the rest.
};

/** The longest name a game can have. */
constexpr size_t kLongestSaveName = 32;

/** A game's file. */
std::vector<uint8_t> packGame(const World &world, const std::string &name);
/** Reads its name and progress only; false if it isn't one of the episode's. */
bool unpackStart(const std::vector<uint8_t> &file, int episode, SavedGame &out);
/** Reads one; false if it isn't one of the episode's. */
bool unpackGame(const std::vector<uint8_t> &file, const Data &data, SavedGame &out);

/** The file in a slot, from 0: Reluva's own, or else the one beside the game. */
std::optional<std::filesystem::path> findSave(const std::filesystem::path &saves, const std::filesystem::path &dir,
                                              int episode, int slot);
/** The name of the game in a slot; none if there isn't one. */
std::optional<std::string> saveName(const Game &game, int slot);
/** What it keeps; none if it can't be read. */
std::optional<SavedGame> loadGame(const Game &game, int slot);
/** Keeps the level that's being played there; false if the file can't be written. */
bool saveGame(const Game &game, int slot, const std::string &name);

/** What's kept from one time to the next besides (CONFIG): the high scores, the sound, the keys and the options. */
///@{
void loadSettings(Game &game);
void saveSettings(const Game &game);
///@}

} // namespace reluva::keen::galaxy
