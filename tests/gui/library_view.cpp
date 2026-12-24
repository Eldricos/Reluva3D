// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "gui/library_view.h"
#include "tests/support/test.h"

#include <algorithm>

namespace {
using namespace reluva;
using namespace reluva::library;

void addGame(Config &config, const std::string &target, const std::string &engine, const std::string &game,
             const std::string &description) {
    config.set(target, "engine", engine);
    config.set(target, "gameid", game);
    config.set(target, "description", description);
}

// Four games: three with metadata records (src/engines/*/metadata), one
// without, which shows "Unknown" for every fact.
Config library() {
    Config config;
    addGame(config, "jk", "sith", "jk", "Star Wars Jedi Knight");
    addGame(config, "nfs3", "nfs", "nfs3", "Need for Speed III");
    addGame(config, "clue", "clue", "clue", "Clue Chronicles");
    addGame(config, "mod", "sith", "notagame", "My Mod");
    return config;
}

std::vector<std::string> listed(const Config &config, const FilterState &filter,
                                const std::vector<std::string> &missing = {}) {
    std::vector<std::string> out;
    for (const auto &target : config.targets())
        if (matchesFilter(config, target, filter, std::find(missing.begin(), missing.end(), target) == missing.end()))
            out.push_back(target);
    std::sort(out.begin(), out.end());
    return out;
}

using List = std::vector<std::string>;

// The search box looks in the game's name, whatever the case.
void testSearch(const std::filesystem::path &) {
    const Config config = library();
    CHECK(listed(config, {}) == (List{"clue", "jk", "mod", "nfs3"}));
    CHECK(listed(config, {"jedi"}) == List{"jk"});
    CHECK(listed(config, {"SPEED iii"}) == List{"nfs3"});
    CHECK(listed(config, {"ED"}) == (List{"jk", "nfs3"}));
    CHECK(listed(config, {"nothing like it"}).empty());

    // A game without a name is found by its target.
    Config unnamed;
    unnamed.set("quake", "engine", "idtech3");
    CHECK(listed(unnamed, {"QUA"}) == List{"quake"});
}

// Each filter keeps the games with that value; "Unknown" is a game without
// one, and an empty value doesn't filter.
void testFilters(const std::filesystem::path &) {
    const Config config = library();
    FilterState filter;
    filter.values["genre"] = "Racing";
    CHECK(listed(config, filter) == List{"nfs3"});
    filter.values["genre"] = "Unknown";
    CHECK(listed(config, filter) == List{"mod"});
    filter.values["genre"] = "";
    filter.values["engine"] = "sith";
    CHECK(listed(config, filter) == (List{"jk", "mod"}));
    filter.values["release_year"] = "1997";
    CHECK(listed(config, filter) == List{"jk"});

    FilterState installed;
    installed.values["status"] = "Available";
    CHECK(listed(config, installed, {"clue"}) == (List{"jk", "mod", "nfs3"}));
    installed.values["status"] = "Missing";
    CHECK(listed(config, installed, {"clue"}) == List{"clue"});

    // Search and filters together: both must match.
    FilterState both;
    both.search = "star";
    both.values["developer"] = "EA Canada";
    CHECK(listed(config, both).empty());

    const std::map<std::string, std::string> details{{"genre", "Racing"}, {"theme", ""}};
    CHECK(filterValue(config, "nfs3", "genre", details, true) == "Racing");
    CHECK(filterValue(config, "nfs3", "theme", details, true) == "Unknown");
    CHECK(filterValue(config, "nfs3", "publisher", details, true) == "Unknown");
    CHECK(filterValue(config, "nfs3", "engine", details, true) == "nfs");
    CHECK(filterValue(config, "nfs3", "status", details, false) == "Missing");
}

// Favourites only, and favourites first in the list's order.
void testFavourites(const std::filesystem::path &) {
    Config config = library();
    config.set("clue", "favourite", "1");
    config.set("mod", "favourite", "0");
    CHECK(isFavourite(config, "clue") && !isFavourite(config, "mod") && !isFavourite(config, "jk"));
    FilterState favourites;
    favourites.favouritesOnly = true;
    CHECK(listed(config, favourites) == List{"clue"});

    std::map<std::string, Cells> cells;
    for (const auto &target : config.targets())
        cells[target][kName] = config.get(target, "description");
    List order = config.targets();
    sortTargets(order, config, cells, {}, {kName, true, true});
    CHECK(order == (List{"clue", "mod", "nfs3", "jk"}));
    sortTargets(order, config, cells, {}, {kName, false, true});
    CHECK(order == (List{"clue", "jk", "nfs3", "mod"}));
    sortTargets(order, config, cells, {}, {kName, true, false});
    CHECK(order == (List{"clue", "mod", "nfs3", "jk"}));
}

// The list's order by each kind of column: text in any case, play time and
// dates by their value rather than their text, sizes by bytes, years as
// numbers; a blank cell last either way, ties by target.
void testSort(const std::filesystem::path &) {
    Config config;
    for (const char *target : {"a", "b", "c", "d"})
        config.set(target, "engine", "sith");
    std::map<std::string, Cells> cells;
    cells["a"][kName] = "beta";
    cells["b"][kName] = "Alpha";
    cells["c"][kName] = "gamma";
    cells["d"][kName] = "alpha";
    List order{"a", "b", "c", "d"};
    sortTargets(order, config, cells, {}, {kName, true, false});
    CHECK(order == (List{"b", "d", "a", "c"}));
    sortTargets(order, config, cells, {}, {kName, false, false});
    CHECK(order == (List{"c", "a", "b", "d"}));

    // "59 s" would come after "1 h 0 m" as text.
    config.set("a", "play_seconds", "59");
    config.set("b", "play_seconds", "3600");
    config.set("c", "play_seconds", "120");
    config.set("d", "play_seconds", "not a number");
    cells["a"][kPlayTime] = "59 s";
    cells["b"][kPlayTime] = "1 h 0 m";
    cells["c"][kPlayTime] = "0 h 2 m";
    cells["d"][kPlayTime] = "0 s";
    sortTargets(order, config, cells, {}, {kPlayTime, true, false});
    CHECK(order == (List{"d", "a", "c", "b"}));
    sortTargets(order, config, cells, {}, {kPlayTime, false, false});
    CHECK(order == (List{"b", "c", "a", "d"}));

    // A game added before the date was kept has a blank: last both ways.
    config.set("a", "date_added", "300");
    config.set("b", "date_added", "100");
    config.set("c", "date_added", "200");
    cells["a"][kDateAdded] = "1970-01-01";
    cells["b"][kDateAdded] = "1970-01-01";
    cells["c"][kDateAdded] = "1970-01-01";
    sortTargets(order, config, cells, {}, {kDateAdded, true, false});
    CHECK(order == (List{"b", "c", "a", "d"}));
    sortTargets(order, config, cells, {}, {kDateAdded, false, false});
    CHECK(order == (List{"a", "c", "b", "d"}));

    // Sizes by their bytes; a size not found yet is blank.
    const std::map<std::string, uint64_t> sizes{{"a", 2048}, {"b", 900}, {"c", 1u << 30}};
    cells["a"][kInstallSize] = "2.0 KiB";
    cells["b"][kInstallSize] = "900 B";
    cells["c"][kInstallSize] = "1.0 GiB";
    sortTargets(order, config, cells, sizes, {kInstallSize, true, false});
    CHECK(order == (List{"b", "a", "c", "d"}));
    sortTargets(order, config, cells, sizes, {kInstallSize, false, false});
    CHECK(order == (List{"c", "a", "b", "d"}));

    cells["a"][kReleaseYear] = "1998";
    cells["b"][kReleaseYear] = "999";
    cells["c"][kReleaseYear] = "1998";
    sortTargets(order, config, cells, {}, {kReleaseYear, true, false});
    CHECK(order == (List{"b", "a", "c", "d"}));
    sortTargets(order, config, cells, {}, {kReleaseYear, false, false});
    CHECK(order == (List{"a", "c", "b", "d"}));
}

// Collections: names, membership, and renaming or deleting one across every
// game.
void testCollections(const std::filesystem::path &) {
    const std::vector<std::string> names{"Racing", "With: colon 12", "Twenty"};
    CHECK(decodeCollections(encodeCollections(names)) == names);
    CHECK(decodeCollections("").empty());
    CHECK(decodeCollections("6:Racing99:cut") == List{"Racing"});
    CHECK(decodeCollections("x:Racing").empty());

    std::vector<std::string> collections{"Racing", "Favourite shooters"};
    CHECK(collectionName("  Classics\t", collections, {}) == "Classics");
    CHECK(collectionName("   ", collections, {}).empty());
    CHECK(collectionName("Two\nlines", collections, {}).empty());
    CHECK(collectionName("Racing", collections, {}).empty());
    CHECK(collectionName(" Racing ", collections, "Racing") == "Racing");

    Config config = library();
    config.set("nfs3", "collections", toggledMembership(config, "nfs3", "Racing"));
    config.set("jk", "collections", toggledMembership(config, "jk", "Favourite shooters"));
    config.set("jk", "collections", toggledMembership(config, "jk", "Racing"));
    CHECK(decodeCollections(config.get("jk", "collections")) == (List{"Favourite shooters", "Racing"}));
    config.set("jk", "collections", toggledMembership(config, "jk", "Racing"));
    CHECK(decodeCollections(config.get("jk", "collections")) == List{"Favourite shooters"});

    FilterState racing;
    racing.collection = "Racing";
    CHECK(listed(config, racing) == List{"nfs3"});

    config.set("clue", "collections", encodeCollections({"Racing", "Favourite shooters"}));
    renameCollection(config, collections, "Racing", "Driving");
    CHECK(collections == (List{"Driving", "Favourite shooters"}));
    CHECK(decodeCollections(config.get(Config::kGlobalSection, "library_collections")) == collections);
    CHECK(decodeCollections(config.get("nfs3", "collections")) == List{"Driving"});
    CHECK(decodeCollections(config.get("clue", "collections")) == (List{"Driving", "Favourite shooters"}));
    CHECK(listed(config, racing).empty());

    deleteCollection(config, collections, "Favourite shooters");
    CHECK(collections == List{"Driving"});
    CHECK(decodeCollections(config.get(Config::kGlobalSection, "library_collections")) == List{"Driving"});
    CHECK(decodeCollections(config.get("clue", "collections")) == List{"Driving"});
    CHECK(decodeCollections(config.get("jk", "collections")).empty());
    CHECK(config.hasSection("jk"));
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.library_view", {
                                                                     {"search", testSearch},
                                                                     {"filters", testFilters},
                                                                     {"favourites", testFavourites},
                                                                     {"sort order", testSort},
                                                                     {"collections", testCollections},
                                                                 });
