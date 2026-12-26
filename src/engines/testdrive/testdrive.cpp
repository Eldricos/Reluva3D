// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Test Drive's MetaEngine (the releases it recognises, checking their
// files) and its Engine.

#include "audio/mixer.h"
#include "audio/pc_speaker.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/testdrive/formats/program.h"
#include "engines/testdrive/game/display.h"
#include "engines/testdrive/game/game.h"
#include "engines/testdrive/game/player_driver.h"
#include "engines/testdrive/game/player_input.h"
#include "engines/testdrive/game_data.h"
#include "engines/testdrive/game_files.h"

#include <map>
#include <memory>
#include <string>

namespace reluva::testdrive {

namespace {

constexpr const char *kGameId = "testdrive";
constexpr const char *kTitle = "Test Drive";
constexpr const char *kSmoothDriving = "smooth_driving";
constexpr const char *kSmallSpeaker = "small_speaker";

// Detection reads a program's start and size alone, so a copy whose disk
// check was altered, as the one these are of, is the same release as one
// whose wasn't (docs/engines/testdrive/README.md).
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Test Drive (1.1, EGA)",
     "en",
     "dos",
     {{kProgram, "87baf9ce1af8088513dbc20cef37d257", 66517},
      {kTitlePictures, "12cf2d753e86af1a07837264477a18a4", 17801},
      {kTunes, "eb3215bf93e4d7ddf29bd7f147facbac", 2679}}},
};

// Releases not listed yet, by their files alone; used only when nothing
// there matches, and the program reads (TestdriveMetaEngine::detect).
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Test Drive (EGA, unknown release)",
     "",
     "dos",
     {{kProgram, "", -1}, {kCarList, "", -1}, {kTitlePictures, "", -1}, {kTunes, "", -1}}},
};

/** The game, from its intro on. */
class TestdriveEngine : public Engine {
public:
    TestdriveEngine(System &system, const GameTarget &target)
        : _system(system), _dir(target.path), _saves(target.savePath), _settings(target.settings),
          _volume(settings::volume(target.settings, settings::kMasterVolume)) {}

    Error run() override {
        GameData data;
        if (Error err = data.open(_dir))
            return err;
        _system.setWindowTitle(kTitle);
        const auto speaker = std::make_shared<audio::PcSpeaker>(Display::kTicksPerSecond, isOn(kSmallSpeaker));
        audio::Mixer mixer(_system.audioRate());
        mixer.setMasterVolume(_volume);
        mixer.playOutput(speaker, audio::SoundType::kEffects);
        const bool isHeard = !audio::startMixerOutput(_system, mixer);
        Display display(_system, data, [&](const audio::SpeakerTone &tone) { speaker->step(tone); }, _settings);
        PlayerDriver driver(display, data, isOn(kSmoothDriving));
        const Error err = Game(display, data, driver, _saves).run();
        if (isHeard)
            _system.stopAudio();
        return err;
    }

private:
    bool isOn(const char *setting) const {
        const auto found = _settings.find(setting);
        return found != _settings.end() && found->second == "1";
    }

    System &_system;
    std::filesystem::path _dir;
    std::filesystem::path _saves; ///< Where the scores are kept.
    std::map<std::string, std::string> _settings;
    int _volume;
};

/** The engine as the launcher sees it. */
class TestdriveMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "testdrive"; }
    const char *name() const override { return kTitle; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectFromTable(id(), kVariants, dir);
        if (!found.empty())
            return found;
        found = detectFromTable(id(), kFallback, dir);
        // The game rests on the tables in its program, so a release whose
        // aren't found can't be played, whatever its files are called.
        std::vector<uint8_t> bytes;
        Program program;
        if (!found.empty() && (readGameFile(dir, kProgram, bytes) || readProgram(bytes, program)))
            found.clear();
        return found;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verifyFiles(dir, neededFiles(dir)) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    // The program is a DOS one, without an icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = !detectFromTable(id(), kVariants, dir).empty();
        return {kTitle, "", known ? "1.1" : "", known ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "The game has no saved games.";
        caps.fpsRestriction =
            "The game draws 12.5 pictures a second, as many as its driving has steps, or up to 100 with Smooth Driving.";
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.manualPause = true;
        caps.drivingControls = true;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? PlayerInput::actions() : std::vector<InputAction>{};
    }

    std::vector<GameOption> engineOptions() const override {
        return {{kPictureShape,
                 "Picture Shape",
                 "The screens of 1987 made the picture a fifth taller than its pixels are when they're square.",
                 false,
                 {{"", "Original (4:3)"}, {kSquarePixels, "Square Pixels"}},
                 false,
                 {}},
                {kSmoothDriving,
                 "Smooth Driving",
                 "The road moves up to 100 times a second, not 12.5 as in the original. What you see is then up to\n"
                 "a twelfth of a second later. The driving itself is the same.",
                 false,
                 {},
                 false,
                 {}},
                {kSmallSpeaker,
                 "Small Speaker",
                 "Sounds thin, as through the little speaker in a PC, and not as the plain notes it was given.",
                 false,
                 {},
                 false,
                 {}}};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TestdriveEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::testdrive

namespace reluva {

const MetaEngine &testdriveMetaEngine() {
    static const testdrive::TestdriveMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
