// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/engine.h"
#include "engines/strata/game/world.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::strata {

/** The slots a game is saved in: eight chosen in the menu, the quicksave, and the one made as each map starts. */
constexpr int kSaveSlots = 8;
constexpr const char *kQuickSave = "quick";
constexpr const char *kAutoSave = "auto";

/** What a save says of itself, read without loading the game. */
struct SaveHeader {
    std::string label; // what the player typed, or the map's title
    std::string map;   // the map's name
    std::string mapTitle;
    std::string project; // the project's title, so another project's saves are left alone
    int skill = 0;
    int episode = 0;
    uint32_t ticks = 0;  // played on the map so far
    int64_t written = 0; // Unix seconds
};

/** Whether `id` names a save slot: slot1 to slot8, quick or auto. */
bool validSaveId(const std::string &id);
/** The file a slot is kept in, under the game's save folder. */
std::filesystem::path saveFile(const std::filesystem::path &saveDir, const std::string &id);

/**
 * Writes a save: its header, the inventory the map was started with (to
 * start it again), and everything the World keeps.
 */
Error writeSave(const std::filesystem::path &saveDir, const std::string &id, const SaveHeader &header,
                const Inventory &start, World &world);

/** Reads a save's header alone, checking it's a Strata save of a version this reads. */
Error readSaveHeader(const std::filesystem::path &file, SaveHeader &out);

/**
 * Reads a save into a World made for its map (which loads its state from
 * it) and the inventory its map was started with.
 */
Error readSave(const std::filesystem::path &file, SaveHeader &header, Inventory &start, World &world);

/** The saves of the project titled `project` in `saveDir`, newest first. */
std::vector<SavedGameInfo> listSaves(const std::filesystem::path &saveDir, const std::string &project);

} // namespace reluva::strata
