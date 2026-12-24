// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which can't
// play the game yet (docs/engines/xwing/games/xwa/PLAN.md).

#include "common/verify.h"
#include "engines/engine.h"
#include "engines/xwing/detection.h"
#include "engines/xwing/import.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace reluva::xwing {

namespace {

/** The game running: for now, only the reason it can't. */
class XwingEngine : public Engine {
public:
    explicit XwingEngine(const GameTarget &target) : _target(target) {}

    Error run() override {
        return Error::fail(_target.description + " can't be played yet: Reluva only recognises and imports it so far.");
    }

private:
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class XwingMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "xwing"; }
    const char *name() const override { return "X-Wing"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == kXwa)
            return {kXwaProgram};
        return {};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(dir); }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kXwa)
            return {};
        return {kXwaTitle, "", detectFromTable(id(), detectionTable(), dir).empty() ? "" : "1.0", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kXwa)
            return {};
        return {{"README.TXT", "Readme", ""},
                {"Alliance.rtf", "Troubleshooting Guide", ""},
                {"JOYSTICK.TXT", "Keyboard and Joystick Commands", ""},
                {"License.txt", "License", ""}};
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return verifyFiles(dir, releaseChecks(detectionTable(), fallbackTable(), gameId, dir));
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        if (gameId != kXwa || detectGames(dir).empty())
            return {};
        return missingDiscs(findCds(dir, settings));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return xwing::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return xwing::addToImport(plan, source, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.resumeRestriction = "The game can't be played yet.";
        caps.pauseRestriction = "The game can't be played yet.";
        caps.fpsRestriction = "The game can't be played yet.";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<XwingEngine>(target);
    }
};

} // namespace

} // namespace reluva::xwing

namespace reluva {

const MetaEngine &xwingMetaEngine() {
    static const xwing::XwingMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
