// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine.

#include "engines/engine.h"
#include "engines/lithtech/detection.h"

namespace reluva::lithtech {

namespace {

const char *const kMysteriousJourney2 = "mj2";

/** The game running. None is played yet: it says so. */
class LithtechEngine : public Engine {
public:
    explicit LithtechEngine(const GameTarget &target) : _target(target) {}

    Error run() override { return Error::fail(_target.description + " can't be played yet, only recognised"); }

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

    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        // Lithtech.exe's is the engine's own.
        return gameId == kMysteriousJourney2 ? std::vector<std::string>{"MJ2.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kMysteriousJourney2)
            return title;
        title.name = "Mysterious Journey II";
        if (!detectFromTable(id(), variants(), dir).empty()) {
            title.version = "1.01";
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kMysteriousJourney2)
            return {};
        return {{"ReadMe.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(id(), dir); }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kMysteriousJourney2)
            return caps;
        const char *const why = "Mysterious Journey II can't be played yet";
        caps.resumeRestriction = why;
        caps.pauseRestriction = why;
        caps.fpsRestriction = why;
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
