// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter: the engine's MetaEngine (its name, the releases it
// recognises, importing the game) and its Engine, which can't play the game
// yet (docs/engines/starfighter/PLAN.md).

#include "engines/engine.h"
#include "engines/starfighter/detection.h"

namespace reluva::starfighter {

namespace {

/** The game running: so far, only the reason it can't be. */
class StarfighterEngine : public Engine {
public:
    explicit StarfighterEngine(const GameTarget &target) : _target(target) {}

    Error run() override {
        if (detectGame("", _target.path).empty())
            return Error::fail("Star Wars: Starfighter's files aren't in " + _target.path.string());
        return Error::fail("Reluva recognises and imports Star Wars: Starfighter, but can't play it yet.");
    }

private:
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing the game, and making a StarfighterEngine.
 */
class StarfighterMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "starfighter"; }
    const char *name() const override { return "Star Wars: Starfighter"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {"Game/Europa.exe", "Starfighter.exe"};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verifyGame(dir) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const std::vector<DetectedGame> found = detect(dir);
        const bool known = !found.empty() && !found[0].language.empty();
        return {"Star Wars: Starfighter", "", known ? "1.0" : "", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        // Each is there as a Word or RTF file too, for the CD's own viewer.
        return {{"Install/readme.txt", "Readme", ""},
                {"Install/trouble.rtf", "Troubleshooting Guide", ""},
                {"Install/license.txt", "License", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        const char *const kNotPlayable = "Reluva can't play the game yet.";
        caps.resumeRestriction = kNotPlayable;
        caps.pauseRestriction = kNotPlayable;
        caps.fpsRestriction = kNotPlayable;
        return caps;
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return starfighter::planImport(id(), source);
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<StarfighterEngine>(target);
    }
};

} // namespace

} // namespace reluva::starfighter

namespace reluva {

const MetaEngine &starfighterMetaEngine() {
    static const starfighter::StarfighterMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
