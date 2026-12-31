// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Force Commander in the launcher: finding it and checking its files.

#include "engines/registry.h"

#include "tests/engines/gamepp/install.h"
#include "tests/support/test.h"
#include "tests/support/verify.h"

using namespace reluva;

namespace {

const MetaEngine &engine() {
    return *findEngine("gamepp");
}

// Files that aren't a listed release's are still the game, and said to be
// of a release Reluva doesn't know.
void testUnknownRelease(const std::filesystem::path &tmp) {
    CHECK(engine().detect(tmp).empty());
    test::makeForceCommander(tmp);
    const auto found = engine().detect(tmp);
    CHECK(found.size() == 1);
    if (found.empty())
        return;
    CHECK(found[0].gameId == "forcecommander" && found[0].platform == "windows" && found[0].language.empty());
    CHECK(found[0].description.find("unknown release") != std::string::npos);
    const GameTitleInfo title = engine().titleInfo("forcecommander", tmp);
    CHECK(title.name == "Star Wars: Force Commander" && title.version.empty());
}

// The first CD has everything but the speech: it isn't an install.
void testFirstCd(const std::filesystem::path &tmp) {
    test::makeForceCommander(tmp, false);
    CHECK(engine().detect(tmp).empty());
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeForceCommander(tmp / "game");
    test::checkVerifyGameFiles("gamepp", "forcecommander", tmp / "game", "Resource/focom.exe",
                               "Resource/forcecommand/forcecommand.rpk", "Voice Lines.rpk");
}

// An archive copied in part is told from one that isn't an archive.
void testDamagedArchive(const std::filesystem::path &tmp) {
    test::makeForceCommander(tmp);
    const std::filesystem::path speech = tmp / "Resource" / "forcecommand" / "Voice Lines.rpk";
    const auto complaint = [&](const std::string &data) {
        std::ofstream(speech, std::ios::binary | std::ios::trunc) << data;
        return engine().verifyGameFiles("forcecommander", tmp).message;
    };
    const std::string whole = test::makeRpk(64);
    CHECK(complaint(whole).empty());
    CHECK(complaint(whole.substr(0, 10)).find("Voice Lines.rpk: too short") != std::string::npos);
    CHECK(complaint(whole.substr(0, 40)).find("Voice Lines.rpk: is cut short") != std::string::npos);
    CHECK(complaint(whole.substr(0, whole.size() - 1)).find("Voice Lines.rpk: is cut short") != std::string::npos);
    CHECK(complaint(std::string(100, 'x')).find("Voice Lines.rpk: isn't one") != std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.detection", {{"unknown release", testUnknownRelease},
                                                                  {"first CD", testFirstCd},
                                                                  {"verify game files", testVerify},
                                                                  {"damaged archive", testDamagedArchive}});
