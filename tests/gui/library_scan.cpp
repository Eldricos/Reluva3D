// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/registry.h"
#include "gui/library_maintenance.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <algorithm>
#include <fstream>
#include <vector>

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

void writeBytes(const fs::path &file, const std::vector<uint8_t> &bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// Made-up installs sith's detection knows by their files' names, with the
// CD copies each game asks for as it runs (by their markers), unless
// `discs` is false.
void makeJediKnight(const fs::path &dir, bool discs = true) {
    touch(dir / "JK.EXE");
    touch(dir / "Resource/Res2.gob");
    touch(dir / "Episode/JK1.GOB");
    if (!discs)
        return;
    writeBytes(dir / "cd1/GAMEDATA/RESOURCE/JK_.CD", {0xc4, 0x32, 0x92, 0x69});
    writeBytes(dir / "cd2/GAMEDATA/RESOURCE/JK_.CD", {0x84, 0x33, 0x92, 0x69});
}

void makeMysteries(const fs::path &dir) {
    touch(dir / "JKM.EXE");
    touch(dir / "Resource/JKMRES.GOO");
    touch(dir / "Episode/JKM.GOO");
    writeBytes(dir / "cd1/GAMEDATA/RESOURCE/JK_.CD", {0x29, 0x69, 0x42, 0x3b});
    writeBytes(dir / "cd2/GAMEDATA/RESOURCE/JK_.CD", {0x84, 0x33, 0x92, 0x69});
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

    // Without its CDs the game can't be finished: Discs Needed, but for
    // Developer Mode, which takes the folder as it is.
    const auto bare = tmp / "games" / "Jedi Knight alone";
    makeJediKnight(bare, false);
    const auto parts = maintenance::locateGame(config, "jk", bare, data);
    CHECK(parts.outcome == LocateResult::Outcome::kPartsMissing && parts.missing.find("CD 1") != std::string::npos);
    CHECK(maintenance::sameFolder(config.get("jk", "path"), inside));
    CHECK(maintenance::locateGame(config, "jk", bare, data, false).outcome == LocateResult::Outcome::kLocated);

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

    // An install whose programs are in a folder of it is found once.
    if (findEngine("lithtech")) {
        const fs::path golf = tmp / "scan-golf" / "Mini Golf";
        for (const char *name : {"client.exe", "cshell.dll", "object.lto", "MINIGOLF.REZ"})
            test::writeFile(golf / "Game" / name, test::toBytes("made up"));
        const auto once = maintenance::scanForGames(tmp / "scan-golf", cancel, problem);
        CHECK(once.size() == 1 && fs::path(once[0].second) == golf);
    }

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
                                                                     {"scan for games", testScan},
                                                                 });
