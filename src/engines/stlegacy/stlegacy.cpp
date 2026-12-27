// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine,
// which can't play the game yet.

#include "common/verify.h"
#include "engines/engine.h"
#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/release_files.h"

namespace reluva::stlegacy {

namespace {

const char *const kNotPlayed = "Reluva can't play Star Trek: Legacy yet.";

/** The game, which Reluva can't play yet: it says so, for the launcher to show. */
class StlegacyEngine : public Engine {
public:
    Error run() override {
        return Error::fail("Reluva can't play Star Trek: Legacy yet: it only recognises the game and imports it.");
    }
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing them, and what it says of the game.
 */
class StlegacyMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stlegacy"; }
    const char *name() const override { return "Star Trek: Legacy"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return stlegacy::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return stlegacy::addToImport(id(), plan, file, message);
    }

    // The patches after the release found; an unknown release takes none.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const std::string version = knownVersion(folderLookup(dir));
        if (version.empty())
            return {};
        return {version == "1.2" ? AddonStatus::kInstalled : AddonStatus::kAvailable, AddonStatus::kUnsupported};
    }

    // Every file of the release, by the tables built in (release_files.h).
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyGame(dir, releaseFiles());
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"Legacy.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? gameTitle(folderLookup(dir)) : GameTitleInfo{};
    }

    // What the setup copies beside the program, and what patch 1.2 adds
    // (docs/engines/stlegacy/systems/game-files.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"Readme.txt", "Readme", ""},
                {"STLegacy_1.2_Notes.txt", "1.2 Patch Notes", ""},
                {"license-enus.rtf", "License", ""}};
    }

    // It has a controls screen and key files of its own (ui/controls.xml,
    // Input.map), not looked at for the launcher yet.
    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kUnreviewed;
        caps.resumeRestriction = kNotPlayed;
        caps.pauseRestriction = kNotPlayed;
        caps.fpsRestriction = kNotPlayed;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<StlegacyEngine>();
    }
};

} // namespace

} // namespace reluva::stlegacy

namespace reluva {

const MetaEngine &stlegacyMetaEngine() {
    static const stlegacy::StlegacyMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
