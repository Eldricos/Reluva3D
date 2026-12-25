// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego: the engine's MetaEngine, and its Engine, which opens
// the game's files and plays the game.

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/detection.h"
#include "engines/carmen/game/career.h"
#include "engines/carmen/game/game.h"
#include "engines/carmen/game_data.h"
#include "engines/carmen/ui/controls.h"
#include "engines/engine.h"

#include <ctime>
#include <random>

namespace reluva::carmen {

namespace {

int yearNow() {
    constexpr int kFirstYear = 1900;
    const std::time_t now = std::time(nullptr);
    const std::tm *local = std::localtime(&now);
    return local ? kFirstYear + local->tm_year : 0;
}

/** The game, played from its title. */
class CarmenEngine : public Engine {
public:
    CarmenEngine(System &sys, const GameTarget &target) : _sys(sys), _target(target) {}

    Error run() override {
        GameData data;
        if (Error err = data.open(releases(), _target.path))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
        Sounds sounds(_sys, data, _target.settings);
        const Session session{.settings = _target.settings,
                              .saves = _target.savePath,
                              // As wide as the original's, which is a timer's count as it starts.
                              .seed = uint16_t(std::random_device{}()),
                              .year = yearNow()};
        return play(_sys, data, sounds, session);
    }

private:
    System &_sys;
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

    std::vector<GameOption> engineOptions() const override {
        return {
            {kSoundDevice,
             "Sound Device",
             "What the game's sounds and tunes play on. Sound Blaster has digitised sounds. AdLib has the same tunes, "
             "with the PC speaker's sounds. PC Speaker has its own version of both.",
             false,
             {{kSoundBlasterWord, "Sound Blaster"}, {kAdLibWord, "AdLib"}, {kSpeakerWord, "PC Speaker"}},
             false,
             {}},
            {kEncyclopediaAnswers,
             "Show Encyclopedia Answers",
             "A new rank comes with a question on the encyclopedia the game was sold with, and five wrong answers end "
             "the game. The answer is shown below the question; turn this off to look it up in the book.",
             true,
             {},
             false,
             {}}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.actionBindings = true;
        // Controls takes SDL's joystick events as they come, and polls the pads.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction =
            "A saved case belongs to an agent, who goes on with it after signing in at their desk.";
        caps.pauseRestriction = "Leaving the window pauses the game; Pause/Break hasn't been checked with it yet.";
        caps.fpsRestriction =
            "It draws only when its picture changes, by its own clock, so a cap would change nothing.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? playActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &sys, const GameTarget &target) const override {
        return std::make_unique<CarmenEngine>(sys, target);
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
