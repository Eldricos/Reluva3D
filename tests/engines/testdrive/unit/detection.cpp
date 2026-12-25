// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive in the launcher: finding it, and checking its files.

#include "engines/registry.h"
#include "engines/testdrive/game_files.h"
#include "tests/engines/testdrive/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <string>
#include <string_view>
#include <vector>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("testdrive");
}

void testDetection(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    test::makeTestDrive(tmp / "game");
    const auto found = engine().detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "testdrive" && found[0].platform == "dos");
    // Its version and language are known only for a release that's listed.
    const GameTitleInfo title = engine().titleInfo("testdrive", tmp / "game");
    CHECK(title.name == "Test Drive" && title.version.empty() && title.language.empty());
    // The CGA disk alone, whose program Reluva doesn't know.
    std::filesystem::rename(tmp / "game" / "TDEGA.EXE", tmp / "game" / "TDCGA.EXE");
    CHECK(engine().detect(tmp / "game").empty());
}

void testCarList() {
    const auto read = [](std::string_view text) {
        return testdrive::readCarList({reinterpret_cast<const uint8_t *>(text.data()), text.size()});
    };
    using Names = std::vector<std::string>;
    CHECK(read("").empty());
    CHECK(read("counta\r\nVette\r\n\x1a") == Names({"COUNTA", "VETTE"}));
    // No end to the last line; an empty line; what follows the text's end.
    CHECK(read("a\n\nb") == Names({"A", "B"}));
    CHECK(read("a\r\n\x1a\r\nb\r\n") == Names({"A"}));
    // Not names a file could start with.
    CHECK(read("../a\r\nc:a\r\na\\b\r\na b\r\ntoolong\r\nd\r\n") == Names({"D"}));
    CHECK(read("a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\nl\n").size() == 10);
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeTestDrive(tmp / "one");
    test::checkVerifyGameFiles("testdrive", "testdrive", tmp / "one", "BETA.BIN", "GAS.PES", "XROADA.PES");
    test::makeTestDrive(tmp / "two");
    test::checkVerifyGameFiles("testdrive", "testdrive", tmp / "two", "ALPHA.SS", "ALPHA.BIN", "BETA.BIN");
    test::makeTestDrive(tmp / "three");
    test::checkVerifyGameFiles("testdrive", "testdrive", tmp / "three", "TDSND.SND", "TDEGA.EXE", "CARS.TXT");
    // Without the list of cars, the list is what's missing.
    test::makeTestDrive(tmp / "four");
    test::checkVerifyGameFiles("testdrive", "testdrive", tmp / "four", "CARS.TXT", "SLOGO.PES", "ALPHA.PES");
}

// A picture file and a car's figures that end early, where a copy stopped.
void testCutShort(const std::filesystem::path &tmp) {
    test::makeTestDrive(tmp);
    std::filesystem::resize_file(tmp / "BETASB.PES", 19);
    std::filesystem::resize_file(tmp / "ALPHA.BIN", 1237);
    const std::string message = engine().verifyGameFiles("testdrive", tmp).message;
    CHECK(message.find("BETASB.PES: is cut short") != std::string::npos);
    CHECK(message.find("ALPHA.BIN: is cut short") != std::string::npos);
}

} // namespace

static const test::Suite kSuite("testdrive.unit.detection",
                                {{"detection", testDetection},
                                 {"list of cars", [](const std::filesystem::path &) { testCarList(); }},
                                 {"verify game files", testVerify},
                                 {"files cut short", testCutShort}});
