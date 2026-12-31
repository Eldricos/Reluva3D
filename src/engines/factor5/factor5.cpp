// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which can't
// play the game yet (docs/engines/factor5/games/rogue/PLAN.md).

#include "engines/engine.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/import.h"
#include "engines/factor5/verify.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::factor5 {

namespace {

/** The game running: for now, only the reason it can't. */
class Factor5Engine : public Engine {
public:
    explicit Factor5Engine(const GameTarget &target) : _target(target) {}

    Error run() override {
        return Error::fail(_target.description + " can't be played yet: Reluva only recognises and imports it so far.");
    }

private:
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class Factor5MetaEngine : public MetaEngine {
public:
    const char *id() const override { return "factor5"; }
    const char *name() const override { return "Factor 5"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kRogue)
            return {};
        return {kRogueProgram, "ROGUE.EXE"};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(dir); }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kRogue)
            return {};
        return {kRogueTitle, "", detectFromTable(id(), detectionTable(), dir).empty() ? "" : "1.3", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kRogue)
            return {};
        return {
            {"README.TXT", "Readme", ""}, {"ROGUE.DOC", "Troubleshooting Guide", ""}, {"License.txt", "License", ""}};
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks = releaseChecks(detectionTable(), fallbackTable(), gameId, dir);
        for (FileCheck &check : dataChecks(dir))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        if (gameId != kRogue || detectGames(dir).empty() || !findCdData(dir, settings).empty())
            return {};
        return "Rogue Squadron 3D checks for its CD as it starts and reads its menus' pictures from it, and the CD's "
               "files aren't in this folder or beside it.";
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return factor5::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return factor5::addToImport(plan, source, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.resumeRestriction = "The game can't be played yet.";
        caps.pauseRestriction = "The game can't be played yet.";
        caps.fpsRestriction = "The game can't be played yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<Factor5Engine>(target);
    }
};

} // namespace

} // namespace reluva::factor5

namespace reluva {

const MetaEngine &factor5MetaEngine() {
    static const factor5::Factor5MetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
