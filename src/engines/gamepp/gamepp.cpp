// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game++, the engine of Star Wars: Force Commander: the engine's MetaEngine
// (what the launcher knows of it and of the game) and its Engine, which
// can't play the game yet and says so (docs/engines/gamepp/PLAN.md).

#include "engines/engine.h"
#include "engines/gamepp/detection.h"
#include "engines/gamepp/import.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::gamepp {

namespace {

/** The game asked for: for now, only told that it can't be played. */
class GameppEngine : public Engine {
public:
    explicit GameppEngine(const GameTarget &target) : _target(target) {}

    Error run() override {
        return Error::fail(_target.description + " can't be played yet: this version of Reluva only recognises it.");
    }

private:
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a GameppEngine to run one.
 */
class GameppMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "gamepp"; }
    const char *name() const override { return "Game++"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectGame(id(), folderLookup(dir));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return gamepp::planImport(id(), source);
    }
    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return gamepp::addToImport(plan, source, message);
    }
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? gamepp::missingContent(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    // The language comes from detection; only 1.0 is known by its files.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {"Star Wars: Force Commander", "", knownRelease(dir) ? "1.0" : "", ""};
    }

    // The game's own icon before its launcher's.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"Resource/focom.exe", "Force.exe"}
                                 : std::vector<std::string>{};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"Readme.txt", "Readme", ""},
                {"Install/Focom.rtf", "Troubleshooting Guide", ""},
                {"Install/CINEMATICDOC.txt", "Cutscene Script", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "Reluva can't play the game yet, so there's nothing to continue.";
        caps.pauseRestriction = "Reluva can't play the game yet.";
        caps.fpsRestriction = "Reluva can't play the game yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<GameppEngine>(target);
    }
};

} // namespace

} // namespace reluva::gamepp

namespace reluva {

const MetaEngine &gameppMetaEngine() {
    static const gamepp::GameppMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
