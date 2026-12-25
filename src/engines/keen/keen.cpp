// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine.

#include "engines/engine.h"
#include "engines/keen/detection.h"
#include "engines/keen/releases.h"

namespace reluva::keen {

namespace {

const char *const kNotPlayed = "Commander Keen can't be played in Reluva yet";

/** The game running: for now it only says that it can't. */
class KeenEngine : public Engine {
public:
    Error run() override { return Error::fail(std::string(kNotPlayed) + ": it's only recognised and imported."); }
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a KeenEngine to run one.
 */
class KeenMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "keen"; }
    const char *name() const override { return "Commander Keen"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return keen::planImport(id(), source);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return keen::verifyGameFiles(gameId, dir);
    }

    // DOS programs have no icon, so the launcher makes one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        const Game *game = findGame(gameId);
        return game ? std::vector<std::string>{game->program()} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const Game *game = findGame(gameId);
        if (!game)
            return {};
        const bool known = isKnownRelease(*game, dir);
        return {game->title, "", known ? game->version : "", known ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (!findGame(gameId))
            return caps;
        caps.resumeRestriction = kNotPlayed;
        caps.pauseRestriction = kNotPlayed;
        caps.fpsRestriction = kNotPlayed;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<KeenEngine>();
    }
};

} // namespace

} // namespace reluva::keen

namespace reluva {

const MetaEngine &keenMetaEngine() {
    static const keen::KeenMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
