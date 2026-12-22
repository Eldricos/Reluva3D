// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR as a whole, without any game's files: the basic engine test, run
// by ctest and CI. It makes a small install of its own, takes the engine
// through what playing does, and writes what happens into a record (counts,
// checksums: tests/support/record.h), compared with
// tests/engines/phoenixvr/data/engine-record.txt.
//
//   reluva-tests phoenixvr.engine [--update]
//
// So far it only checks the install isn't taken for a game: add steps as
// the engine learns to read and run its games (see
// tests/engines/idtech3/engine.cpp), then --update and review the record.

#include "engines/registry.h"

#include "tests/support/record.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <fstream>

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    std::filesystem::create_directories(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("phoenixvr");
    if (!engine)
        return test::fail("phoenixvr isn't registered");
    rec.add("detect.games", static_cast<int64_t>(engine->detect(dir).size()));
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/phoenixvr/data/engine-record.txt", "phoenixvr.engine",
              "tests/engines/phoenixvr/engine.cpp");
}

// Verify Game Files on a made-up install: the program, the menus' script, and the logos' and each level's,
// which must have a warp.
void verifyTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    const auto write = [&](const std::string &name, const char *text) {
        std::filesystem::create_directories((dir / name).parent_path());
        std::ofstream(dir / name, std::ios::binary) << text;
    };
    write("game.exe", "MZ");
    write("Script.lst", "[warp]:Main_Menu.vr, Main_Menu.tst\r\n");
    write("logos.lst", "[warp]:LoadBack.vr, LoadBack.tst\r\n");
    for (int level = 1; level <= 5; level++)
        write("level" + std::to_string(level) + "/script.lst", "[warp]:hall.vr, hall.tst\r\n");
    test::checkVerifyGameFiles("phoenixvr", "shmummy", dir, "level3/Script.lst", "level2/Script.lst",
                               "level1/Script.lst");
}

} // namespace

static const reluva::test::Suite
    kSuite("phoenixvr.engine", {
                                   {"play through", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                                   {"verify game files", [](const std::filesystem::path &tmp) { verifyTest(tmp); }},
                               });
