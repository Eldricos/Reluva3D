// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: recognising the games, and Verify Game Files.

#include "engines/agi/detection.h"

#include "common/fs.h"
#include "engines/registry.h"
#include "tests/engines/agi/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("agi");
    CHECK(engine && engine->detect(tmp).empty());
}

void testUnknownRelease(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("agi");
    if (!engine)
        return test::fail("agi isn't registered");
    test::madeUpGame("MG").write(tmp / "game");
    auto found = engine->detect(tmp / "game");
    CHECK(found.size() == 1);
    if (found.size() != 1)
        return;
    CHECK(found[0].engineId == "agi" && found[0].gameId == "mumg");
    CHECK(found[0].description == "Mixed-Up Mother Goose (unknown release)");
    CHECK(found[0].language.empty() && found[0].platform.empty());
    CHECK(engine->titleInfo("mumg", tmp / "game").language.empty());

    std::ofstream(tmp / "game" / "agidata.ovl") << "The DOS interpreter's.";
    found = engine->detect(tmp / "game");
    CHECK(found.size() == 1 && found[0].platform == "dos");
}

void testAnotherGame(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("agi");
    test::madeUpGame("OTHER").write(tmp / "game");
    CHECK(engine && engine->detect(tmp / "game").empty());
}

void testVerifyUnknown(const std::filesystem::path &tmp) {
    test::madeUpGame("MG").write(tmp / "game");
    test::checkVerifyGameFiles("agi", "mumg", tmp / "game", "vol.1", "vol.2", "vol.0");
}

void testVerifyListed(const std::filesystem::path &tmp) {
    const auto dir = tmp / "game";
    test::madeUpGame("MG").write(dir);
    std::vector<ReleaseFile> release;
    for (const char *name : {"logdir", "picdir", "viewdir", "snddir", "vol.0", "vol.1", "vol.2", "object", "words.tok"})
        release.push_back(
            {name, int64_t(std::filesystem::file_size(dir / name)), "", fs::md5File(dir / name, 0).value_or("")});
    CHECK(!verifyGame(release, dir));

    // One byte of a resource, which only the release's sums can tell.
    std::fstream volume(dir / "vol.2", std::ios::binary | std::ios::in | std::ios::out);
    volume.seekp(100);
    volume.put(9);
    volume.close();
    const Error damaged = verifyGame(release, dir);
    CHECK(damaged && damaged.message.find("vol.2: ") != std::string::npos);
    CHECK(damaged.message.find("vol.1") == std::string::npos);
    CHECK(!verifyGame({}, dir));

    std::filesystem::remove(dir / "vol.2");
    const Error missing = verifyGame(release, dir);
    CHECK(missing && missing.message.find("vol.2 is missing") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.detection", {
                                                                  {"empty folder", testEmptyFolder},
                                                                  {"unknown release", testUnknownRelease},
                                                                  {"another game", testAnotherGame},
                                                                  {"verify an unknown release", testVerifyUnknown},
                                                                  {"verify a listed release", testVerifyListed},
                                                              });
