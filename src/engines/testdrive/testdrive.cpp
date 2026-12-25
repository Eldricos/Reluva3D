// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's MetaEngine (the releases it recognises, checking their
// files) and its Engine, which can't play the game yet.

#include "common/verify.h"
#include "engines/engine.h"
#include "engines/testdrive/formats/program.h"
#include "engines/testdrive/game_files.h"

namespace reluva::testdrive {

namespace {

constexpr const char *kGameId = "testdrive";
constexpr const char *kTitle = "Test Drive";

// Detection reads a program's start and size alone, so a copy whose disk
// check was altered, as the one these are of, is the same release as one
// whose wasn't (docs/engines/testdrive/README.md).
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Test Drive (1.1, EGA)",
     "en",
     "dos",
     {{kProgram, "87baf9ce1af8088513dbc20cef37d257", 66517},
      {kTitlePictures, "12cf2d753e86af1a07837264477a18a4", 17801},
      {kTunes, "eb3215bf93e4d7ddf29bd7f147facbac", 2679}}},
};

// Releases not listed yet, by their files alone; used only when nothing
// there matches, and the program reads (TestdriveMetaEngine::detect).
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Test Drive (EGA, unknown release)",
     "",
     "dos",
     {{kProgram, "", -1}, {kCarList, "", -1}, {kTitlePictures, "", -1}, {kTunes, "", -1}}},
};

/** The game, which so far only says it can't be played. */
class TestdriveEngine : public Engine {
public:
    Error run() override {
        return Error::fail("The game can't be played yet: so far Reluva only recognises it and checks its files.");
    }
};

/** The engine as the launcher sees it. */
class TestdriveMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "testdrive"; }
    const char *name() const override { return kTitle; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectFromTable(id(), kVariants, dir);
        if (!found.empty())
            return found;
        found = detectFromTable(id(), kFallback, dir);
        // The game rests on the tables in its program, so a release whose
        // aren't found can't be played, whatever its files are called.
        std::vector<uint8_t> bytes;
        Program program;
        if (!found.empty() && (readGameFile(dir, kProgram, bytes) || readProgram(bytes, program)))
            found.clear();
        return found;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verifyFiles(dir, neededFiles(dir)) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    // The program is a DOS one, without an icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = !detectFromTable(id(), kVariants, dir).empty();
        return {kTitle, "", known ? "1.1" : "", known ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "The game has no saved games.";
        caps.pauseRestriction = "The game can't be played in Reluva yet.";
        caps.fpsRestriction = "The game can't be played in Reluva yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &, const GameTarget &) const override {
        return std::make_unique<TestdriveEngine>();
    }
};

} // namespace

} // namespace reluva::testdrive

namespace reluva {

const MetaEngine &testdriveMetaEngine() {
    static const testdrive::TestdriveMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
