// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the launcher's own files (launcher*.cpp) share: Launcher is one
// class drawn from several files, one per part of its window.

#include "common/config.h"
#include "engines/engine.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace reluva::launcher_parts {

/** The library list's columns, in their order there. */
enum LibraryColumn {
    kName,
    kLastPlayed,
    kPlayTime,
    kInstallSize,
    kDeveloper,
    kPublisher,
    kReleaseYear,
    kGenre,
    kTheme,
    kESRB,
    kLanguage,
    kVersion,
    kDateAdded,
    kColumnCount
};
/** A library column: its heading, its settings key, whether it shows before the player chooses, its width. */
struct ColumnInfo {
    const char *label;
    const char *key;
    bool defaultVisible;
    float width;
};
/** Every column, by LibraryColumn. */
inline constexpr std::array<ColumnInfo, kColumnCount> kColumns = {{{"Name", "name", true, 240},
                                                                   {"Last Played", "last_played", true, 140},
                                                                   {"Time Spent Playing", "play_time", true, 150},
                                                                   {"Installation Size", "install_size", false, 125},
                                                                   {"Developer", "developer", false, 150},
                                                                   {"Publisher", "publisher", false, 150},
                                                                   {"Release Year", "release_year", false, 100},
                                                                   {"Genre", "genre", false, 150},
                                                                   {"Theme", "theme", false, 150},
                                                                   {"ESRB", "esrb", false, 70},
                                                                   {"Language", "language", false, 100},
                                                                   {"Version", "version", false, 100},
                                                                   {"Date Added", "date_added", false, 100}}};

/** A filter in the library's toolbar: its label, and its key (kept as "filter_<key>"). */
struct LibraryFilter {
    const char *label;
    const char *key;
};
/** The toolbar's filters, in their order there. */
inline constexpr std::array<LibraryFilter, 7> kLibraryFilters = {{{"Genre", "genre"},
                                                                  {"Developer", "developer"},
                                                                  {"Publisher", "publisher"},
                                                                  {"Release year", "release_year"},
                                                                  {"Theme", "theme"},
                                                                  {"Engine", "engine"},
                                                                  {"Installation", "status"}}};

/** A play statistic (seconds, or a Unix time) from a game's settings; 0 when unset or not a number. */
long long statValue(const Config &config, const std::string &name, const char *key);
/** The day a game was added, or "" for one added before the date was recorded (it sorts last). */
std::string addedDate(long long value);
/** When a game was last played, to the minute, or "Never". */
std::string playedDate(long long value);
/** Time spent playing: seconds under a minute, else hours and minutes. */
std::string playDuration(long long seconds);
/** The facts Reluva holds on a game (game_metadata.h), by key. */
std::map<std::string, std::string> gameDetails(const std::string &engine, const std::string &id);
/** The selected game's details panel. */
void drawGameDetails(const Config &config, const std::string &target, bool available, const GameAddons &addons,
                     const GameTitleInfo &release);
/** A language's name in English for its code ("de"), or the code when unknown. */
std::string languageName(const std::string &code);
/** A size in bytes, in the largest binary unit that keeps it at 1 or more. */
std::string sizeLabel(uint64_t bytes);
/**
 * A list of names stored in one setting, each as its length, a colon and
 * itself, so a name may hold any character. Reading stops at the first
 * entry that isn't whole.
 */
///@{
std::vector<std::string> decodeCollections(const std::string &value);
std::string encodeCollections(const std::vector<std::string> &names);
///@}
/** A folder in `root` for a game imported into it: `gameId`, or `gameId`-2, -3... when that's taken. */
std::filesystem::path freeGameFolder(const std::filesystem::path &root, const std::string &gameId);
/** Whether `path` is, holds or is inside the player's own data in `dataDir`: saves, icons or settings. */
bool overlapsPersonalData(const std::filesystem::path &path, const std::filesystem::path &dataDir);
/** True when the player marked the game a favourite. */
bool isFavourite(const Config &config, const std::string &target);

} // namespace reluva::launcher_parts
