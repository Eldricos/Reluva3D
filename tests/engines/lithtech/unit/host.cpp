// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Mysterious Journey II's process (engines/lithtech/host/game_process.h)
// before its program runs: what's cleared away, and what it says of a
// folder without the game's files. The program itself is the game-files
// test's (gamedata.cmake).
//
//   reluva-tests lithtech.unit.host

#include "engines/lithtech/host/game_process.h"
#include "tests/support/test.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

constexpr uint32_t kMemoryMb = 64;

// The files a run that didn't exit left are removed, and no others.
void testLeftovers(const stdfs::path &tmp) {
    const stdfs::path temporary = tmp / "save" / "WINDOWS" / "TEMP";
    stdfs::create_directories(temporary);
    for (const char *name : {"csh1F.TMP", "cfx343.TMP", "FonF4.TMP", "csh.txt", "mine.TMP"})
        std::ofstream(temporary / name) << "left";
    const lithtech::GameProcess game(tmp / "game", tmp / "save", kMemoryMb);
    for (const char *name : {"csh1F.TMP", "cfx343.TMP", "FonF4.TMP"})
        CHECK(!stdfs::exists(temporary / name));
    CHECK(stdfs::exists(temporary / "csh.txt") && stdfs::exists(temporary / "mine.TMP"));
}

void testMissingFiles(const stdfs::path &tmp) {
    stdfs::create_directories(tmp / "game");
    lithtech::GameProcess game(tmp / "game", {}, kMemoryMb);
    uint32_t exitCode = 0;
    CHECK(game.run(exitCode).message == "Lithtech.exe isn't loaded");
    const Error missing = game.load();
    CHECK(missing && missing.message.rfind("No msvcirt.dll in ", 0) == 0);

    std::ofstream(tmp / "game" / "MSVCIRT.DLL") << "not a library";
    lithtech::GameProcess again(tmp / "game", {}, kMemoryMb);
    const Error damaged = again.load();
    CHECK(damaged && damaged.message.rfind("msvcirt.dll: ", 0) == 0);
}

} // namespace

static const reluva::test::Suite
    kSuite("lithtech.unit.host", {
                                     {"leftovers", [](const stdfs::path &tmp) { testLeftovers(tmp / "a"); }},
                                     {"missing files", [](const stdfs::path &tmp) { testMissingFiles(tmp / "b"); }},
                                 });
