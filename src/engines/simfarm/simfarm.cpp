// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimFarm's MetaEngine, and an Engine that can't play it yet
// (docs/engines/simfarm/PLAN.md).

#include "engines/engine.h"
#include "engines/simfarm/detection.h"

namespace reluva::simfarm {

namespace {

/** The game's own program, once Reluva's Windows 3.1 has what it calls. */
class SimfarmEngine : public Engine {
public:
    // The launcher puts the game's name before this in its status line.
    Error run() override {
        return Error::fail("The game can't be played yet: Reluva only recognizes it and imports it.");
    }
};

/** The engine as the launcher sees it. */
class SimfarmMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "simfarm"; }
    const char *name() const override { return "SimFarm"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return simfarm::planImport(source);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verifyFiles(dir, gameFileChecks(dir)) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = isKnownRelease(dir);
        return {"SimFarm", "", known ? "1.0c" : "", known ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "SimFarm can't be played in Reluva yet.";
        caps.pauseRestriction = caps.resumeRestriction;
        caps.fpsRestriction = caps.resumeRestriction;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<SimfarmEngine>();
    }
};

} // namespace

} // namespace reluva::simfarm

namespace reluva {

const MetaEngine &simfarmMetaEngine() {
    static const simfarm::SimfarmMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
