// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Torque Game Builder: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine,
// which so far only says that the game can't be played yet: see
// docs/engines/tgb/games/majestymanor/PLAN.md.

#include "engines/engine.h"
#include "engines/tgb/detection.h"

namespace reluva::tgb {

namespace {

const char *const kGameId = "majestymanor";

class TgbEngine : public Engine {
public:
    Error run() override {
        return Error::fail("Reluva can't play The Haunting of Majesty Manor yet: so far it only recognises and "
                           "imports it.");
    }
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing them, and making a TgbEngine to run one.
 */
class TgbMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "tgb"; }
    const char *name() const override { return "Torque Game Builder"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"GHOST Hunters.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "G.H.O.S.T. Hunters: The Haunting of Majesty Manor";
        if (!detectFromTable(id(), variants(), dir).empty())
            title.language = "English";
        return title;
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return tgb::planImport(id(), source);
    }

    Error verifyGameFiles(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        return tgb::verifyGameFiles(dir);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = caps.pauseRestriction = caps.fpsRestriction = "Reluva can't play this game yet";
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<TgbEngine>();
    }
};

} // namespace

} // namespace reluva::tgb

namespace reluva {

const MetaEngine &tgbMetaEngine() {
    static const tgb::TgbMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
