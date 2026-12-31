// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director: the engine's MetaEngine (its name, the releases it recognises,
// what the launcher says of each, making an Engine to run one) and its
// Engine. So far it recognises and imports its game, and doesn't play it.

#include "engines/director/detection.h"
#include "engines/engine.h"

namespace reluva::director {

namespace {

const char *const kNotPlayed = "Battlegammon isn't played yet";

/**
 * The game running: for now only the word that it can't be.
 */
class DirectorEngine : public Engine {
public:
    Error run() override {
        return Error::fail("Reluva can't play Battlegammon yet: so far it recognises the game, imports it and checks "
                           "its files.");
    }
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a DirectorEngine to run one.
 */
class DirectorMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "director"; }
    const char *name() const override { return "Director"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kBattlegammonId ? std::vector<std::string>{"BG01.ICO", "Bg02.ico"}
                                         : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kBattlegammonId)
            return title;
        title.name = "Battlegammon";
        if (!detectFromTable(id(), variants(), dir).empty())
            title.language = "English";
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kBattlegammonId)
            return {};
        return {{"Battlegammonmanual.PDF", "Manual (PDF)", ""}, {"BG HELP.HLP", "Help file", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kBattlegammonId ? director::missingParts(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return director::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return director::addToImport(plan, file, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kBattlegammonId ? director::verifyGameFiles(dir) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kBattlegammonId)
            return caps;
        // Its options and setup pages have no keys to set.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = kNotPlayed;
        caps.pauseRestriction = kNotPlayed;
        caps.fpsRestriction = kNotPlayed;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<DirectorEngine>();
    }
};

} // namespace

} // namespace reluva::director

namespace reluva {

const MetaEngine &directorMetaEngine() {
    static const director::DirectorMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
