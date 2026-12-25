// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's MetaEngine: what the launcher knows of its games. None
// can be played yet (docs/engines/jedi/games/darkforces/PLAN.md).

#include "engines/engine.h"
#include "engines/jedi/detection.h"

namespace reluva::jedi {

namespace {

/** The game, which so far only says it can't be played. */
class JediEngine : public Engine {
public:
    Error run() override { return Error::fail("It can't be played yet: so far Reluva only recognises it."); }
};

/** The engine as the launcher sees it. */
class JediMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "jedi"; }
    const char *name() const override { return "Jedi"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kDarkForces ? verifyGame(dir) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    // A DOS program holds no icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kDarkForces ? std::vector<std::string>{"DARK.EXE"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kDarkForces)
            return {};
        return {"Star Wars: Dark Forces", "", programVersion(dir), isKnownRelease(dir) ? "English" : ""};
    }

    // Both are beside the program in the digital edition; the CD has only the
    // readme, outside the game's folder.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kDarkForces)
            return {};
        return {{"Manual.pdf", "Manual (PDF)", ""}, {"README.TXT", "Readme", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kDarkForces)
            return caps;
        caps.resumeRestriction = "The game can't be played in Reluva yet.";
        caps.pauseRestriction = "The game can't be played in Reluva yet.";
        caps.fpsRestriction = "The game can't be played in Reluva yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<JediEngine>();
    }
};

} // namespace

} // namespace reluva::jedi

namespace reluva {

const MetaEngine &jediMetaEngine() {
    static const jedi::JediMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
