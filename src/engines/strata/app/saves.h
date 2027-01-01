// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/engine.h"
#include "engines/strata/game/world.h"
#include "engines/strata/render/renderer.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva {
class Serializer;
}

namespace reluva::strata {

/** The slots a game is saved in: eight chosen in the menu, the quicksave, and the one made as each map starts. */
constexpr int kSaveSlots = 8;
constexpr const char *kQuickSave = "quick";
constexpr const char *kAutoSave = "auto";

/** The most bytes of UTF-8 a save's typed name may have. */
constexpr size_t kMaxSaveName = 40;
/** How wide a save's picture of the view is, in pixels; its height keeps the view's proportions. */
constexpr int kThumbnailWidth = 160;

/** What a save says of itself, read without loading the game. */
struct SaveHeader {
    std::string label; // what the player typed, or the map's title, skill and time
    std::string map;   // the map's name
    std::string mapTitle;
    std::string project; // the project's title, so another project's saves are left alone
    int skill = 0;
    int episode = 0;
    uint32_t ticks = 0;  // played on the map so far
    int64_t written = 0; // Unix seconds
    Frame thumbnail;     // the view when it was saved, 8-bit; none for a version 6 save, or one made at a map's start
};

/** `view` made kThumbnailWidth wide, each pixel the one nearest it; empty for an empty view. */
Frame thumbnailOf(const Frame &view);

/** Whether `id` names a save slot: slot1 to slot8, quick or auto. */
bool validSaveId(const std::string &id);
/** The file a slot is kept in, under the game's save folder. */
std::filesystem::path saveFile(const std::filesystem::path &saveDir, const std::string &id);

/** An inventory as saves and recordings keep it; a load fails on a weapon or armour class out of range. */
void syncInventory(Serializer &s, Inventory &inv);

/** A pack as saves (from version 14) and recordings (from 2) keep it; a load fails on more than it holds. */
void syncPack(Serializer &s, std::vector<PackItem> &pack);

/** The newest version of a save, which writeSave() writes, and the oldest readSave() reads. */
///@{
constexpr uint32_t kSaveVersion = 18;
constexpr uint32_t kOldestSaveVersion = 6;
///@}

/**
 * An episode's floors as the game keeps them (docs/engines/strata/systems/gameplay.md#floors): each one left, as it
 * was left, and the one in play as it was come to, to start it again from. Each is a World's state, as worldBytes()
 * makes it.
 */
struct KeptFloors {
    std::vector<std::pair<std::string, std::vector<uint8_t>>> left; // by map name, in the order first left
    std::vector<uint8_t> arrival;                                   // none when the map in play is no floor
};

/** Everything `world` keeps, to make it again with worldFromBytes(). */
std::vector<uint8_t> worldBytes(World &world);
/**
 * Puts back what worldBytes() kept into a World made for the same map.
 * @param version the save version the bytes were made in
 */
Error worldFromBytes(const std::vector<uint8_t> &bytes, World &world, uint32_t version = kSaveVersion);

/**
 * Writes a save: its header, the inventory the map was started with (to
 * start it again), everything the World keeps, and the episode's floors.
 * @param version an older one than kSaveVersion, what it didn't have left out, for tests of reading old saves
 * @param others what players 2 on started the map with, a split screen game's
 */
Error writeSave(const std::filesystem::path &saveDir, const std::string &id, const SaveHeader &header,
                const Inventory &start, World &world, uint32_t version = kSaveVersion, const KeptFloors &floors = {},
                const std::vector<Inventory> &others = {});

/** Reads a save's header alone, checking it's a Strata save of a version this reads. */
Error readSaveHeader(const std::filesystem::path &file, SaveHeader &out);

/**
 * Reads a save into a World made for its map (which loads its state from
 * it), the inventory its map was started with, the floors kept (none
 * before version 9), and what players 2 on started it with, one for each
 * (a new game's before version 18).
 */
Error readSave(const std::filesystem::path &file, SaveHeader &header, Inventory &start, World &world,
               KeptFloors *floors = nullptr, std::vector<Inventory> *others = nullptr);

/** The saves of the project titled `project` in `saveDir`, newest first. */
std::vector<SavedGameInfo> listSaves(const std::filesystem::path &saveDir, const std::string &project);

} // namespace reluva::strata
