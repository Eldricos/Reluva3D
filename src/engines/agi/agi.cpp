// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sierra's Adventure Game Interpreter: the engine's MetaEngine, and its Engine.

#include "engines/agi/detection.h"
#include "engines/engine.h"

namespace reluva::agi {

namespace {

constexpr const char *kNotYetPlayable = "Reluva can't play the game yet, only find it and check its files.";

/** The game running: so far only the reason why it can't. */
class AgiEngine : public Engine {
public:
    Error run() override { return Error::fail(kNotYetPlayable); }
};

/** The engine as the launcher sees it. */
class AgiMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "agi"; }
    const char *name() const override { return "AGI"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMotherGooseId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyGame(motherGooseFiles(), dir);
    }

    // The interpreter: a DOS program, with no icon to find in it.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kMotherGooseId ? std::vector<std::string>{"agi"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMotherGooseId)
            return {};
        const auto found = detect(dir);
        const bool english = !found.empty() && found[0].language == "en";
        return {"Mixed-Up Mother Goose", "", "", english ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kMotherGooseId)
            return caps;
        // Its menus have none: Special holds the sound, the monitor and the joystick.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = kNotYetPlayable;
        caps.pauseRestriction = kNotYetPlayable;
        caps.fpsRestriction = kNotYetPlayable;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<AgiEngine>();
    }
};

} // namespace

} // namespace reluva::agi

namespace reluva {

const MetaEngine &agiMetaEngine() {
    static const agi::AgiMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
