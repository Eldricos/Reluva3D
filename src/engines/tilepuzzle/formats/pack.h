// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::tilepuzzle {

/** The files in a game's folder: its list of levels, and its own artwork if it has any. */
///@{
constexpr const char *kPackFile = "game.pack";
constexpr const char *kTilesFile = "tiles.png";
///@}
/** What stands for silence where a tune's file would be. */
constexpr const char *kNoMusic = "none";

/**
 * A game made with the engine: a folder with a list of levels, in the
 * order they're played, and their files. Its file is described in
 * docs/engines/tilepuzzle/formats/pack.md.
 */
struct Pack {
    /** A level and the file it's in. */
    struct Entry {
        std::string file; // as staysInFolder has it, like every file named here
        Level level;
        std::string music; // a tune's file or kNoMusic; empty: the game's
    };

    std::filesystem::path folder;
    std::string title;
    std::string author;
    std::string music; // of the title and the menus, as a level's
    std::vector<Entry> levels;

    /** Reads the folder's game and all its levels; an error names the file. */
    static Error load(const std::filesystem::path &folder, Pack &out);
    /** Reads only the title: empty if the folder holds no game. */
    static std::string readTitle(const std::filesystem::path &folder);
    /**
     * The files the folder's game names that aren't there, of those it can be
     * played without: the first 100, among its first 1000.
     */
    static std::vector<std::string> missingFiles(const std::filesystem::path &folder);
    /** The file of the tune heard on the title screen, and in a level; empty for silence. */
    ///@{
    std::string titleTune() const;
    std::string levelTune(size_t index) const;
    ///@}
    /** Writes the list of levels, but not the levels. */
    Error saveList() const;
    /** Writes one level's file. */
    Error saveLevel(size_t index) const;
    /** A file name for a new level that neither the list nor the folder has. */
    std::string freeFileName() const;
};

/** What a new level starts as: an empty room with a player and an exit. */
Level startingLevel();
/** Makes a folder into a new game with one starting level; an error if it holds a game already. */
Error createPack(const std::filesystem::path &folder, const std::string &title);

} // namespace reluva::tilepuzzle
