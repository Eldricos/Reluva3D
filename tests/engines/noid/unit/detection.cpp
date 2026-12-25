// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Avoid the Noid in the launcher: finding it and checking its files.

#include "engines/registry.h"
#include "tests/engines/noid/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("noid");
}

void testDetection(const std::filesystem::path &tmp) {
    std::filesystem::create_directories(tmp / "empty");
    CHECK(engine().detect(tmp / "empty").empty());
    test::makeNoid(tmp / "game");
    const auto found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "noid" && found[0].platform == "dos");
    // Its version and language are known only for a release that's listed.
    const GameTitleInfo title = engine().titleInfo("noid", tmp / "game");
    CHECK(title.name == "Avoid the Noid" && title.version.empty() && title.language.empty());
    // Another program's NOID.EXE isn't the game.
    std::filesystem::remove(tmp / "game" / "NOID.XXZ");
    CHECK(engine().detect(tmp / "game").empty());
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeNoid(tmp / "game");
    test::checkVerifyGameFiles("noid", "noid", tmp / "game", "NOID.XXZ", "MAN.XXZ", "NOID.EXE");
    test::makeNoid(tmp / "other");
    test::checkVerifyGameFiles("noid", "noid", tmp / "other", "MAN.XXZ", "NOID.EXE", "NOID.XXZ");
    // A program that isn't all there, though what is there is right.
    test::makeNoid(tmp / "cut");
    std::filesystem::resize_file(tmp / "cut" / "NOID.EXE", 1299);
    CHECK(engine().verifyGameFiles("noid", tmp / "cut").message.find("NOID.EXE: cut short") != std::string::npos);
    // One of version 1.1's size that isn't it is damaged, not another release.
    test::writeFile(tmp / "cut" / "NOID.EXE", test::makeDosProgram(106292));
    CHECK(engine().verifyGameFiles("noid", tmp / "cut").message.find("NOID.EXE: as long as") != std::string::npos);
    CHECK(engine().verifyGameFiles("other", tmp / "other"));
}

} // namespace

static const test::Suite kSuite("noid.unit.detection",
                                {{"detection", testDetection}, {"verify game files", testVerify}});
