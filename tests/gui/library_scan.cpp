// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/registry.h"
#include "engines/stgenerations/formats/resources.h"
#include "gui/library_maintenance.h"
#include "tests/support/test.h"

#include <algorithm>
#include <fstream>

namespace {
using namespace reluva;
namespace fs = std::filesystem;
using maintenance::LocateResult;

void touch(const fs::path &file) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << "x";
}

// These tests find games through sith's detection, so a build that leaves
// sith out (engines.cfg) skips them.
bool sithBuilt() {
    return findEngine("sith") != nullptr;
}

// Made-up installs sith's detection knows by their files' names.
void makeJediKnight(const fs::path &dir) {
    touch(dir / "JK.EXE");
    touch(dir / "Resource/Res2.gob");
    touch(dir / "Episode/JK1.GOB");
}

void makeMysteries(const fs::path &dir) {
    touch(dir / "JKM.EXE");
    touch(dir / "Resource/JKMRES.GOO");
    touch(dir / "Episode/JKM.GOO");
}

Config library(const fs::path &jkPath) {
    Config config;
    config.set("jk", "engine", "sith");
    config.set("jk", "gameid", "jk");
    config.set("jk", "description", "Old name");
    config.set("jk", "path", jkPath.string());
    config.set("jk", "import_owned", "1");
    config.set("jk", "play_seconds", "120");
    return config;
}

// Locate Game points a target at a folder that holds its game, keeping its
// settings and history; another game's folder, or one another target has,
// changes nothing.
void testLocate(const fs::path &tmp) {
    if (!sithBuilt())
        return;
    const auto moved = tmp / "games" / "Jedi Knight";
    makeJediKnight(moved);
    const auto data = tmp / "data";

    Config config = library(tmp / "gone");
    const auto result = maintenance::locateGame(config, "jk", moved, data);
    CHECK(result.outcome == LocateResult::Outcome::kLocated);
    CHECK(maintenance::sameFolder(config.get("jk", "path"), moved));
    CHECK(config.get("jk", "description") == "Jedi Knight: Dark Forces II (unknown release)");
    CHECK(config.get("jk", "play_seconds") == "120");
    // Reluva didn't make the new folder, so Remove mustn't delete it.
    CHECK(!config.has("jk", "import_owned"));
    CHECK(!config.has("jk", "portable_path"));

    // The same folder again keeps what it was given.
    config.set("jk", "import_owned", "1");
    CHECK(maintenance::locateGame(config, "jk", moved, data).outcome == LocateResult::Outcome::kLocated);
    CHECK(config.get("jk", "import_owned") == "1");

    // Inside the data folder, the path is kept relative too, for portable use.
    const auto inside = data / "library" / "jk";
    makeJediKnight(inside);
    CHECK(maintenance::locateGame(config, "jk", inside, data).outcome == LocateResult::Outcome::kLocated);
    CHECK(config.get("jk", "portable_path") == "library/jk");

    // Another game's folder.
    const auto mots = tmp / "games" / "Mysteries";
    makeMysteries(mots);
    Config before = library(tmp / "gone");
    Config other = before;
    CHECK(maintenance::locateGame(other, "jk", mots, data).outcome == LocateResult::Outcome::kNotThere);
    CHECK(maintenance::locateGame(other, "jk", tmp / "nothing here", data).outcome == LocateResult::Outcome::kNotThere);
    CHECK(other.values("jk") == before.values("jk"));

    // A folder another target already has.
    other.set("jk-copy", "engine", "sith");
    other.set("jk-copy", "gameid", "jk");
    other.set("jk-copy", "path", moved.string());
    const auto taken = maintenance::locateGame(other, "jk", moved, data);
    CHECK(taken.outcome == LocateResult::Outcome::kOtherTarget && taken.otherTarget == "jk-copy");
    CHECK(other.values("jk") == before.values("jk"));
}

// Star Trek: Generations' install without its CDs: Locate Game doesn't
// point the entry at it, but says what's missing (the launcher then asks
// for the discs); with the entry's own cd1/cd2 naming the CDs it does.
void testLocateNeedsDiscs(const fs::path &tmp) {
    if (!findEngine("stgenerations"))
        return;
    const auto install = tmp / "Generations";
    touch(install / "DATA/COMMON.DAT");
    {
        // An executable that names the game: an unlisted release, found by it.
        std::string exe(0x200, '\0');
        exe[0] = 'M';
        exe[1] = 'Z';
        const std::string title = "Star Trek Generations";
        exe.replace(0x100, title.size(), title);
        std::ofstream(install / "sgens.exe", std::ios::binary) << exe;
    }
    const auto cd = tmp / "CD";
    for (const auto *f = stgenerations::dataFiles(); f->name; f++)
        touch(f->installed ? install / "DATA" / f->name : cd / "GENS" / f->name);

    Config config;
    config.set("stg", "engine", "stgenerations");
    config.set("stg", "gameid", "stgenerations");
    config.set("stg", "path", (tmp / "gone").string());
    const Config before = config;
    const auto asked = maintenance::locateGame(config, "stg", install, tmp / "data");
    CHECK(asked.outcome == LocateResult::Outcome::kPartsMissing);
    CHECK(asked.missing.find("CDs") != std::string::npos && asked.game.gameId == "stgenerations");
    CHECK(config.values("stg") == before.values("stg"));

    // Developer mode's Use Folder as It Is: located without the check.
    Config asIs = before;
    CHECK(maintenance::locateGame(asIs, "stg", install, tmp / "data", false).outcome ==
          LocateResult::Outcome::kLocated);
    CHECK(maintenance::sameFolder(asIs.get("stg", "path"), install));

    config.set("stg", "cd1", cd.string());
    CHECK(maintenance::locateGame(config, "stg", install, tmp / "data").outcome == LocateResult::Outcome::kLocated);
    CHECK(maintenance::sameFolder(config.get("stg", "path"), install));
}

// Scan for Games finds games in the folder and every folder below it, once
// each, without following links; games already added are found too (the
// launcher leaves them out by duplicateTarget).
void testScan(const fs::path &tmp) {
    if (!sithBuilt())
        return;
    const auto root = tmp / "drive";
    makeJediKnight(root / "Games" / "Jedi Knight");
    makeMysteries(root / "Games" / "LucasArts" / "Mysteries");
    touch(root / "Documents" / "notes.txt");
    std::error_code ec;
    fs::create_directory_symlink(root / "Games" / "Jedi Knight", root / "Shortcut to Jedi Knight", ec);
    const bool linked = !ec;

    std::atomic<bool> cancel{false};
    std::string problem;
    auto found = maintenance::scanForGames(root, cancel, problem);
    CHECK(problem.empty());
    std::vector<std::string> games;
    for (const auto &[game, folder] : found)
        games.push_back(game.gameId + " " + fs::path(folder).filename().string());
    std::sort(games.begin(), games.end());
    CHECK(games == (std::vector<std::string>{"jk Jedi Knight", "mots Mysteries"}));
    if (!linked)
        test::fail("no folder link could be made here, so not following one went untested");

    // The root itself can be the game.
    found = maintenance::scanForGames(root / "Games" / "Jedi Knight", cancel, problem);
    CHECK(found.size() == 1 && found[0].first.gameId == "jk");
    if (found.empty())
        return;

    // What the launcher leaves out: a game a target has already.
    Config config;
    config.set("jk", "engine", "sith");
    config.set("jk", "gameid", "jk");
    config.set("jk", "path", (root / "Games" / "Jedi Knight").string());
    CHECK(maintenance::duplicateTarget(config, found[0].first, found[0].second) == "jk");
    CHECK(maintenance::duplicateTarget(config, found[0].first, (root / "Games").string()).empty());

    // Cancelled before it starts: nothing is walked.
    cancel = true;
    CHECK(maintenance::scanForGames(root, cancel, problem).empty());

    // A folder that isn't there.
    cancel = false;
    CHECK(maintenance::scanForGames(tmp / "missing", cancel, problem).empty());
    CHECK(!problem.empty());
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.library_scan", {
                                                                     {"locate game", testLocate},
                                                                     {"locate game needs discs", testLocateNeedsDiscs},
                                                                     {"scan for games", testScan},
                                                                 });
