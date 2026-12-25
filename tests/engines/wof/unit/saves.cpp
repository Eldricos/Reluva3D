// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The champions and the puzzles played, kept from one run to the next in a
// folder of Reluva's, with files made up here.

#include "engines/wof/saves.h"

#include "common/stream.h"
#include "tests/engines/wof/install.h"
#include "tests/support/test.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;
using namespace reluva::wof;

namespace {

namespace stdfs = std::filesystem;

GameData open(const stdfs::path &game) {
    GameData data;
    CHECK(!data.open(game));
    return data;
}

void testKept(const stdfs::path &tmp) {
    const stdfs::path game = tmp / "game";
    test::makeWof(game);
    test::writeBytes(game / "CLIST.DAT", writeChampions(std::vector<Champion>{{"THEIRS", 1, 500}}));
    const Saves saves(tmp / "reluva" / "wof");

    // Nothing has been: it's as the game's folder has it, and nothing is made.
    GameData data = open(game);
    CHECK(!saves.load(data) && data.champions.size() == 1 && !data.puzzles.used(0) && data.puzzles.used(1));
    CHECK(!stdfs::exists(tmp / "reluva"));

    data.puzzles.setUsed(0, true);
    data.puzzles.setUsed(1, false);
    saves.keep(data.puzzles);
    data = open(game);
    CHECK(!saves.load(data) && data.puzzles.used(0) && !data.puzzles.used(1) && data.champions[0].name == "THEIRS");
    saves.keep(std::vector<Champion>{{"OURS", 2, 900}, {"B", 1, 200}});
    data = open(game);
    CHECK(!saves.load(data) && data.champions.size() == 2 && data.champions[0].name == "OURS");
    // An empty list is one too: the game's own doesn't come back.
    saves.keep(std::vector<Champion>{});
    data = open(game);
    CHECK(!saves.load(data) && data.champions.empty());

    // Only what they are is left there, and the game's own are as they were.
    size_t files = 0;
    for (const auto &entry : stdfs::directory_iterator(tmp / "reluva" / "wof"))
        files += entry.is_regular_file();
    CHECK(files == 2 && stdfs::file_size(tmp / "reluva" / "wof" / "USED.DAT") == 34);
    std::vector<uint8_t> bytes;
    CHECK(readFile(game / "ANSWERS.DAT", bytes) && bytes == test::wofPuzzles());
}

void testDamaged(const stdfs::path &tmp) {
    test::makeWof(tmp / "game");
    const Saves saves(tmp / "saves");
    GameData data = open(tmp / "game");
    for (const char *name : {"USED.DAT", "CLIST.DAT"}) {
        saves.keep(data.puzzles);
        saves.keep(data.champions);
        test::writeBytes(tmp / "saves" / name, {1});
        const Error e = saves.load(data);
        CHECK(e && e.message.find(name) != std::string::npos && e.message.find("backup") != std::string::npos);
    }
}

void testNowhere(const stdfs::path &tmp) {
    test::makeWof(tmp / "game");
    GameData data = open(tmp / "game");
    // A file is in the folder's place: it's only said.
    test::writeBytes(tmp / "taken", {1});
    for (const stdfs::path &folder : {tmp / "taken", stdfs::path()}) {
        const Saves saves(folder);
        saves.keep(data.puzzles);
        saves.keep(data.champions);
        CHECK(!saves.load(data));
    }
    CHECK(stdfs::file_size(tmp / "taken") == 1);
    // One that can't be put in place leaves what was there, and nothing beside it.
    stdfs::create_directories(tmp / "saves" / "USED.DAT" / "full");
    Saves(tmp / "saves").keep(data.puzzles);
    CHECK(stdfs::is_directory(tmp / "saves" / "USED.DAT") && !stdfs::exists(tmp / "saves" / "USED.DAT.new"));
}

} // namespace

static const test::Suite kSuite("wof.unit.saves",
                                {{"kept", testKept}, {"damaged", testDamaged}, {"nowhere to keep them", testNowhere}});
