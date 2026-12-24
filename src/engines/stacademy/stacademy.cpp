// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Starfleet Academy: the engine's MetaEngine (its name,
// recognising and importing the game) and its Engine. The game can't be
// played yet: docs/engines/stacademy/PLAN.md.

#include "engines/engine.h"
#include "engines/stacademy/detection.h"

namespace reluva::stacademy {

namespace {

constexpr const char *kNotPlayable = "Star Trek: Starfleet Academy can't be played yet, only added and imported.";

class StacademyEngine : public Engine {
public:
    Error run() override { return Error::fail(kNotPlayable); }
};

/** The engine as the launcher sees it. */
class StacademyMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stacademy"; }
    const char *name() const override { return "Star Trek: Starfleet Academy"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return stacademy::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return stacademy::addToImport(plan, source, message);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? stacademy::missingParts(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return stacademy::verifyGameFiles(dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {name(), "", isKnownRelease(dir) ? "1.00" : "", ""};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"sfa.exe", "sfad3d.exe"} : std::vector<std::string>{};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"readme.txt", "Readme", ""}, {"netproft.txt", "Net Profit Guide", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.resumeRestriction = kNotPlayable;
        caps.pauseRestriction = kNotPlayable;
        caps.fpsRestriction = kNotPlayable;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<StacademyEngine>();
    }
};

} // namespace

} // namespace reluva::stacademy

namespace reluva {

const MetaEngine &stacademyMetaEngine() {
    static const stacademy::StacademyMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
