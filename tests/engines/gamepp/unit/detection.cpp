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
    CHECK(engine().addons("forcecommander", tmp).patch == AddonStatus::kUnsupported);
}

// Neither CD has all an install does, so neither is taken for one.
void testCds(const std::filesystem::path &tmp) {
    test::writeMadeUp(tmp / "1", test::firstCdInstalled());
    test::writeMadeUp(tmp / "2", {test::speechArchive()});
    CHECK(engine().detect(tmp / "1").empty() && engine().detect(tmp / "2").empty());
}

void testVerify(const std::filesystem::path &tmp) {
    test::makeForceCommander(tmp / "game");
    test::checkVerifyGameFiles("gamepp", "forcecommander", tmp / "game", "Resource/focom.exe",
                               "Resource/forcecommand/forcecommand.rpk", "Voice Lines.rpk");
}

// An archive copied in part is named, with what's wrong.
void testDamagedArchive(const std::filesystem::path &tmp) {
    test::makeForceCommander(tmp);
    const std::filesystem::path speech = tmp / gamepp::kSpeechArchive;
    std::vector<uint8_t> data;
    CHECK(readFile(speech, data) && !data.empty());
    data.pop_back();
    CHECK(writeFile(speech, data));
    const Error err = engine().verifyGameFiles("forcecommander", tmp);
    CHECK(err.message.find("Voice Lines.rpk: is cut short") != std::string::npos);
    CHECK(err.message.find("forcecommand.rpk:") == std::string::npos);
}

} // namespace

static const reluva::test::Suite kSuite("gamepp.unit.detection", {{"unknown release", testUnknownRelease},
                                                                  {"CDs", testCds},
                                                                  {"verify game files", testVerify},
                                                                  {"damaged archive", testDamagedArchive}});
