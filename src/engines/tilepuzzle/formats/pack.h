// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/formats/story.h"
#include "engines/tilepuzzle/game/medals.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::tilepuzzle {

/** The files in a game's folder: its list of levels, and its own artwork if it has any. */
///@{
constexpr const char *kPackFile = "game.pack";
constexpr const char *kTilesFile = "tiles.png";
///@}
/** The most lives a game can start with, or a player have. */
constexpr int kMostLives = 99;
/** What a player has won in a game. */
struct Winnings {
    int levels = 0; // beaten
    int medals = 0; // of any kind
    int silver = 0; // or gold
    int gold = 0;
    int treasures = 0;
    /** Counts a level beaten, its medal and the treasures found in it. */
    void add(Medal medal, int found);
};

/** What opens a chapter: so many levels beaten, medals won or treasures found, in the whole game. */
struct Needs {
    int count = 0; // 0: it's open from the start
    int Winnings::*of = &Winnings::levels;
    /** Equal when they need the same. */
    bool operator==(const Needs &) const = default;
};
/** Reads what follows `needs:`, "6 silver"; empty is nothing. */
bool parseNeeds(std::string_view text, Needs &out);
/** The same as text; empty for nothing. */
std::string writeNeeds(const Needs &needs);
/** What it needs in words, "6 silver medals". */
std::string needsText(const Needs &needs);

/** A story and the file it's in. */
struct Tale {
    std::string file; // empty: there's none
    Story story;
    std::string problem; // why the file couldn't be read, with the story empty
    /** Whether there's something to tell. */
    bool ready() const { return !file.empty() && problem.empty() && !story.empty(); }
    /** Equal when both are, and in the same file. */
    bool operator==(const Tale &) const = default;
};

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
        std::string music; // a tune's file or kNoMusic; empty: the chapter's
        Tale before{};     // told before it's played, and once it's beaten
        Tale after{};
    };
    /** Levels that belong together: from its first to the next chapter's. */
    struct Chapter {
        std::string title;
        Needs needs;
        std::string music; // as a level's; empty: the game's
        size_t first = 0;  // in `levels`, or its size: chapters are in the levels' order, and may have none
        /** Equal when their lines and their place are. */
        bool operator==(const Chapter &) const = default;
    };

    std::filesystem::path folder;
    std::string title;
    std::string author;
    std::string music; // of the title and the menus, as a level's
    int lives = 0;     // that players start with; 0: there are none, and they can go back a move instead
    std::vector<Entry> levels;
    Entry hub;                     // the level players walk to the others from; without a file, there's none
    std::vector<Chapter> chapters; // the levels before the first are in none
    Tale ending;                   // told once every level is beaten

    /** What stands for the hub where a level's place in the list is asked for. */
    static constexpr size_t kHub = size_t(-1);
    /** Whether players walk to the levels, and don't pick them from lists. */
    bool hasHub() const { return !hub.file.empty(); }
    /** A level by its place in the list, or the hub. */
    ///@{
    const Entry &entry(size_t index) const { return index == kHub ? hub : levels[index]; }
    Entry &entry(size_t index) { return index == kHub ? hub : levels[index]; }
    ///@}
    /** The place in the list of the level in that file, whatever the case of its name; none if no level is. */
    std::optional<size_t> levelIn(const std::string &file) const;
    /** The chapter a level is in, and the end of a chapter's levels. */
    ///@{
    std::optional<size_t> chapterOf(size_t level) const;
    size_t chapterEnd(size_t chapter) const;
    ///@}
    /** Reads the folder's game, its levels and stories; an error names the file. A story can't be the cause of one. */
    static Error load(const std::filesystem::path &folder, Pack &out);
    /** Reads the list alone: its levels and stories have their files' names, and are empty. */
    static Error loadList(const std::filesystem::path &folder, Pack &out);
    /** Reads only the title: empty if the folder holds no game. */
    static std::string readTitle(const std::filesystem::path &folder);
    /** Reads the stories again that couldn't be. */
    void rereadTales();
    /**
     * The files the folder's game names that aren't there, of those it can be
     * played without: the first 100, among its first 1000.
     */
    static std::vector<std::string> missingFiles(const std::filesystem::path &folder);
    /** The file of the tune heard on the title screen, in a chapter and in a level or the hub; empty for silence. */
    ///@{
    std::string titleTune() const;
    std::string chapterTune(std::optional<size_t> chapter) const;
    std::string levelTune(size_t index) const;
    ///@}
    /** Every story it has, tellable or not. */
    std::vector<const Tale *> tales() const;
    /** Writes the list of levels, but not the levels nor the stories. */
    Error saveList() const;
    /** Writes one level's file, or the hub's. */
    Error saveLevel(size_t index) const;
    /** Writes a story's file. */
    Error saveTale(const Tale &tale) const;
    /** A file name for a new level that neither the list nor the folder has. */
    std::string freeFileName() const;
    /** The same for a level called something, not numbered. */
    std::string freeFileName(const std::string &name) const { return freeName("levels/" + name); }
    /** The same for a new story: `stories/<name>.txt`, with a number if that's there. */
    std::string freeStoryName(const std::string &name) const { return freeName("stories/" + name); }

private:
    std::string freeName(const std::string &name) const;
};

/** What a new level starts as: an empty room with a player and an exit. */
Level startingLevel();
/** Makes a folder into a new game with one starting level; an error if it holds a game already. */
Error createPack(const std::filesystem::path &folder, const std::string &title);

} // namespace reluva::tilepuzzle
