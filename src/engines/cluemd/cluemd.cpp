// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Clue: Master Detective's MetaEngine. The game is recognised and its files
// checked, but it can't be played yet: docs/engines/cluemd/PLAN.md.

#include "engines/cluemd/detection.h"
#include "engines/engine.h"

namespace reluva::cluemd {

namespace {

constexpr const char *kNotYet = "Reluva can't play this game yet.";

/** Stands in for the game until it can be played: it only says so. */
class CluemdEngine : public Engine {
public:
    Error run() override {
        return Error::fail("This game can't be played yet. Reluva only recognises it, and checks its files.");
    }
};

/** The engine as the launcher sees it. */
class CluemdMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "cluemd"; }
    const char *name() const override { return kTitle; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return cluemd::verifyGameFiles(gameId, dir);
    }

    // DOS programs have no icon, so the launcher draws one of its own.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    // The game shows no version number.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {kTitle, "", "", isKnownRelease(dir) ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = kNotYet;
        caps.pauseRestriction = kNotYet;
        caps.fpsRestriction = kNotYet;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<CluemdEngine>();
    }
};

} // namespace

} // namespace reluva::cluemd

namespace reluva {

const MetaEngine &cluemdMetaEngine() {
    static const cluemd::CluemdMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
