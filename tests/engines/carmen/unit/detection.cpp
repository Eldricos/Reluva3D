// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego in the launcher: finding it, and checking its files. The
// releases Reluva knows can't be made up, as they're known by their files'
// hashes, so these are of one of the test's own.

#include "engines/carmen/detection.h"
#include "engines/registry.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

#include <set>

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("carmen");
}

void testDetection(const std::filesystem::path &tmp) {
    const std::vector<carmen::Release> releases = {test::makeCarmen(tmp / "game")};
    const auto found = carmen::detectIn(releases, tmp / "game");
    CHECK(found.size() == 1 && found[0].gameId == "carmentime" && found[0].platform == "dos" &&
          found[0].language == "en" && found[0].description == "Where in Time is Carmen Sandiego? (test)");
    CHECK(carmen::findRelease(releases, tmp / "game") == &releases[0]);
    std::filesystem::create_directories(tmp / "empty");
    CHECK(carmen::detectIn(releases, tmp / "empty").empty() && engine().detect(tmp / "empty").empty());

    // Another version's program isn't one of the known ones'.
    CHECK(engine().detect(tmp / "game").empty());
    const GameTitleInfo title = engine().titleInfo("carmentime", tmp / "game");
    CHECK(title.name == "Where in Time is Carmen Sandiego?" && title.version.empty() && title.language.empty());

    // One floppy's files alone aren't the game.
    std::filesystem::remove(tmp / "game" / "COUNTRY.DAT");
    CHECK(carmen::detectIn(releases, tmp / "game").empty());
}

// What the known releases say of themselves: whole, and by none of the
// files the game writes, which differ from one copy to the next.
void testReleases() {
    std::set<std::string> versions;
    for (const carmen::Release &release : carmen::releases()) {
        CHECK(versions.insert(release.version + release.language).second);
        std::set<std::string> names;
        for (const carmen::ReleaseFile &file : release.files) {
            CHECK(names.insert(file.name).second);
            CHECK(file.size > 0 && file.startMd5.size() == 32 && file.md5.size() == 32);
            CHECK((file.startMd5 == file.md5) == (uint64_t(file.size) <= kDetectionHashBytes));
        }
        CHECK(names.contains(carmen::kProgram));
        for (const char *written : {"DETECTIV.DAT", "HALLFAME.DAT", "SAVEGAME.DAT"})
            CHECK(!names.contains(written));
        CHECK(release.program.dataSegment && release.program.font &&
              release.program.texts.contains(carmen::Text::kAbout));
    }
}

void testVerify(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "game";
    const std::vector<carmen::Release> releases = {test::makeCarmen(dir)};
    CHECK(carmen::verify(releases, tmp / "nowhere"));
    // Damaged past what detection looks at.
    std::filesystem::copy(dir, tmp / "late");
    std::fstream late(tmp / "late" / "CAR4.DAT", std::ios::binary | std::ios::in | std::ios::out);
    late.seekp(5500);
    late.put('x');
    late.close();
    CHECK(carmen::detectIn(releases, tmp / "late").size() == 1);
    const Error err = carmen::verify(releases, tmp / "late");
    CHECK(err && err.message.find("CAR4.DAT: its contents are damaged") != std::string::npos &&
          err.message.find("COUNTRY.DAT") == std::string::npos);

    test::checkVerification(
        "carmen", [&] { return carmen::verify(releases, dir); }, dir, "COUNTRY.DAT", "CARMEN.EXE", "BUBBLE.DAT");
    // By the releases Reluva knows, the engine's own.
    CHECK(engine().verifyGameFiles("carmentime", dir));
}

} // namespace

static const test::Suite kSuite("carmen.unit.detection",
                                {{"detection", testDetection},
                                 {"known releases", [](const std::filesystem::path &) { testReleases(); }},
                                 {"verify game files", testVerify}});
