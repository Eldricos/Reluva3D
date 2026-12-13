// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What the library list shows and in what order: search, filters,
// favourites, collections and sorting, kept apart from the launcher's
// window so they can be tested without one.

#include "common/config.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::library {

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

/**
 * A list of names stored in one setting, each as its length, a colon and
 * itself, so a name may hold any character. Reading stops at the first
 * entry that isn't whole.
 */
///@{
std::vector<std::string> decodeCollections(const std::string &value);
std::string encodeCollections(const std::vector<std::string> &names);
///@}
/** True when the player marked the game a favourite. */
bool isFavourite(const Config &config, const std::string &target);

/** What the library list is narrowed to. */
struct FilterState {
    std::string search; // in the game's name, any case
    bool favouritesOnly = false;
    std::string collection;                    // "" for every game
    std::map<std::string, std::string> values; // by a kLibraryFilters key; "" for any
};

/**
 * What `target` has for a filter's key: its engine, "Available" or
 * "Missing" for "status", else its `details` (game_metadata.h); "Unknown"
 * when that's empty.
 */
std::string filterValue(const Config &config, const std::string &target, std::string_view key,
                        const std::map<std::string, std::string> &details, bool available);
/** Whether `target` is listed under `filter`; `available` says its folder is there. */
bool matchesFilter(const Config &config, const std::string &target, const FilterState &filter, bool available);

/** A game's text in each column, as the list shows it. */
using Cells = std::array<std::string, kColumnCount>;
/** The list's order. */
struct SortOrder {
    int column = kName;
    bool ascending = true;
    bool favouritesFirst = false;
};
/**
 * Puts `targets` in `order`. Dates, play time, size and year sort by their
 * value, the rest by their text, any case; a blank cell sorts last either
 * way, and ties go by target name.
 * @param cells Every target's row; `installSizes` the sizes found so far.
 */
void sortTargets(std::vector<std::string> &targets, const Config &config, const std::map<std::string, Cells> &cells,
                 const std::map<std::string, uint64_t> &installSizes, const SortOrder &order);

/**
 * A name typed for a collection, without spaces around it; "" when it's
 * empty, breaks a line, or is one of `collections` other than `current`.
 */
std::string collectionName(const std::string &typed, const std::vector<std::string> &collections,
                           const std::string &current);
/** `target`'s collections with it added to `collection`, or taken out if it was in it, encoded. */
std::string toggledMembership(const Config &config, const std::string &target, const std::string &collection);
/**
 * Renames a collection in `collections`, the "library_collections" setting
 * and every game's memberships. `to` must already be a valid collectionName.
 */
void renameCollection(Config &config, std::vector<std::string> &collections, const std::string &from,
                      const std::string &to);
/** Deletes a collection, as renameCollection renames one; its games stay. */
void deleteCollection(Config &config, std::vector<std::string> &collections, const std::string &name);

} // namespace reluva::library
