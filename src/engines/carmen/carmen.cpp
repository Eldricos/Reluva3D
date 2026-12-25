// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego: the engine's MetaEngine, and its Engine, which so far
// only reads the game's program and says it can't be played.

#include "common/fs.h"
#include "engines/carmen/detection.h"
#include "engines/carmen/formats/program.h"
#include "engines/engine.h"

namespace reluva::carmen {

namespace {

constexpr const char *kNotPlayable = "The game can't be played in Reluva yet.";

/** The game, which can't be played yet: it's started only to say so. */
class CarmenEngine : public Engine {
public:
    explicit CarmenEngine(const GameTarget &target) : _target(target) {}

    Error run() override {
        const Release *release = findRelease(releases(), _target.path);
        const auto file = fs::findFile(_target.path, kProgram);
        if (!release || !file)
            return Error::fail("The game's files in " + _target.path.string() +
                               " are missing, damaged or of a release Reluva doesn't know. Verify Game Files, in the "
                               "launcher, says which.");
        Program program;
        if (Error err = program.open(*file, release->program))
            return Error::fail(std::string(kProgram) + ": " + err.message);
        return Error::fail(std::string(kNotPlayable) + " So far it only recognises the game and checks its files.");
    }

private:
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class CarmenMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "carmen"; }
    const char *name() const override { return "Carmen Sandiego"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectIn(releases(), dir);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verify(releases(), dir) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const Release *release = findRelease(releases(), dir);
        return {kTitle, "", release ? release->version : "", release ? "English" : ""};
    }

    // A DOS program has no icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = kNotPlayable;
        caps.pauseRestriction = kNotPlayable;
        caps.fpsRestriction = kNotPlayable;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget &target) const override {
        return std::make_unique<CarmenEngine>(target);
    }
};

} // namespace

} // namespace reluva::carmen

namespace reluva {

const MetaEngine &carmenMetaEngine() {
    static const carmen::CarmenMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
