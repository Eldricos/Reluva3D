// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Game++, the engine of Star Wars: Force Commander: the engine's MetaEngine
// (what the launcher knows of it and of the game) and its Engine, which
// plays it from its own scripts (docs/engines/gamepp/PLAN.md).

#include "common/fs.h"
#include "engines/engine.h"
#include "engines/gamepp/commands/saved_games.h"
#include "engines/gamepp/controls.h"
#include "engines/gamepp/detection.h"
#include "engines/gamepp/import.h"
#include "engines/gamepp/play_page.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::gamepp {

namespace {

/** Plays the game. */
class GameppEngine : public Engine {
public:
    GameppEngine(System &system, const GameTarget &target) : _page(system, target) {}

    Error run() override { return _page.run(); }

private:
    PlayPage _page;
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

    // One by the game's own setup has settings that name its archives, which its own updater has to add to.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameAddons out;
        const std::string version = gameId == kGameId ? knownVersion(dir) : "";
        if (version == "1.1")
            out.patch = AddonStatus::kInstalled;
        else if (version == "1.0" && !fs::findFile(dir, "Resource/Focom.ini"))
            out.patch = AddonStatus::kAvailable;
        return out;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    // The language comes from detection; the version is known by its files.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {"Star Wars: Force Commander", "", knownVersion(dir), ""};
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
        caps.resume = true;
        caps.actionBindings = true;
        // Its keys are in a file of the install, which it has no screen for.
        caps.nativeControls = NativeControls::kLauncherOnly;
        // All of it goes by the time it's given, which the pause stops.
        caps.manualPause = true;
        // With fewer pictures than its 32 steps, what the scripts do before each comes out otherwise.
        caps.minimumSafeFps = 40;
        caps.maximumSafeFps = 60;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == kGameId && !target.savePath.empty() ? gamepp::savedGames(target.savePath)
                                                                    : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? controlActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<GameppEngine>(system, target);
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
