// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa: the engine's MetaEngine (its name, recognising and importing its
// games, making an Engine to run one) and its Engine. No game runs yet.

#include "engines/engine.h"
#include "engines/ikusa/galaxyangel/import.h"
#include "engines/ikusa/galaxyangel/release.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::ikusa {

namespace {

/**
 * The game started: for now it only says that it can't be played.
 */
class IkusaEngine : public Engine {
public:
    explicit IkusaEngine(const GameTarget &target) : _description(target.description) {}

    Error run() override {
        return Error::fail(_description + " can't be played yet, only imported and its files checked");
    }

private:
    std::string _description;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises and imports, and making an IkusaEngine to run one.
 */
class IkusaMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "ikusa"; }
    const char *name() const override { return "Ikusa"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), galaxyangel::variants(), dir);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == galaxyangel::kId ? std::vector<std::string>{"GA.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != galaxyangel::kId)
            return {};
        return {galaxyangel::kTitle, "", galaxyangel::versionIn(dir), ""};
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == galaxyangel::kId ? galaxyangel::missingContent(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != galaxyangel::kId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, galaxyangel::fileChecks(dir));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return galaxyangel::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return galaxyangel::addToImport(plan, source, message);
    }

    void chooseInImport(ImportPlan &plan, size_t option) const override { galaxyangel::chooseInImport(plan, option); }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.resumeRestriction = "Reluva can't play the game yet.";
        caps.pauseRestriction = "Reluva can't play the game yet.";
        caps.fpsRestriction = "Reluva can't play the game yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<IkusaEngine>(target);
    }
};

} // namespace

} // namespace reluva::ikusa

namespace reluva {

const MetaEngine &ikusaMetaEngine() {
    static const ikusa::IkusaMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
