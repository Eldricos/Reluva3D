// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech: the engine's MetaEngine (its name, recognising and importing
// its games, making an Engine to run one) and its Engine. It can't play a
// game yet (docs/engines/lithtech/games/mgm2/PLAN.md).

#include "engines/engine.h"
#include "engines/lithtech/detection.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::lithtech {

namespace {

/** The game running: for now, only an error that says it can't be yet. */
class LithtechEngine : public Engine {
public:
    explicit LithtechEngine(const GameTarget &target) : _target(target) {}

    Error run() override {
        return Error::fail("Reluva can't play " + _target.description +
                           " yet. It can only be added to the library and imported.");
    }

private:
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a LithtechEngine to run one.
 */
class LithtechMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "lithtech"; }
    const char *name() const override { return "LithTech"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return lithtech::planImport(id(), source);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMgm2Id)
            return MetaEngine::verifyGameFiles(gameId, dir);
        const std::filesystem::path folder = gameFolder(dir);
        return verifyFiles(folder, gameFileChecks(folder));
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != kMgm2Id)
            return {};
        return {"Mini Golf Master 2", "", "", ""};
    }

    // At the top of an import, in Game in an install. icon.ico is the
    // publisher's, not the game's.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kMgm2Id)
            return {};
        return {"MiniGolf.exe", "Game/MiniGolf.exe"};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kMgm2Id)
            return {};
        return {{"instructions.htm", "Instructions", ""},
                {"assets/instructions.htm", "Instructions", ""},
                {"ReadMe.txt", "Readme", ""},
                {"Game/ReadMe.txt", "Readme", ""},
                {"Help.txt", "Troubleshooting", ""},
                {"Game/Help.txt", "Troubleshooting", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kMgm2Id)
            return caps;
        const std::string notYet = "Reluva can't play the game yet.";
        caps.resumeRestriction = notYet;
        caps.pauseRestriction = notYet;
        caps.fpsRestriction = notYet;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<LithtechEngine>(target);
    }
};

} // namespace

} // namespace reluva::lithtech

namespace reluva {

const MetaEngine &lithtechMetaEngine() {
    static const lithtech::LithtechMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
