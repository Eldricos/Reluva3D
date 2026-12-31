// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimFarm's MetaEngine, and the Engine that starts its program.

#include "audio/mixer.h"
#include "audio/sample_synth.h"
#include "common/settings.h"
#include "common/stream.h"
#include "emulation/x86/win16_host.h"
#include "engines/engine.h"
#include "engines/simfarm/controls.h"
#include "engines/simfarm/detection.h"
#include "engines/simfarm/saves.h"

#include <algorithm>
#include <string_view>

namespace reluva::simfarm {

namespace {

constexpr const char *kScreenSize = "screen_size";

// As the CD's setup writes it in the Windows folder. Without it the program
// has no music or sound effects, and waits for each effect to end.
constexpr std::string_view kSettings = "[SimFarm for Windows]\r\n"
                                       "User Name=Maxine\r\n"
                                       "Music=On\r\n"
                                       "Sound Effects=On\r\n"
                                       "Sound Playback=ASYNC\r\n";

// Makes the program's settings file, if it hasn't one yet.
Error makeSettings(const std::filesystem::path &saves) {
    const std::filesystem::path file = saves / "WINDOWS" / "WSIMFARM.INI";
    std::error_code ec;
    if (std::filesystem::exists(file, ec))
        return Error::success();
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec || !writeFile(file, {kSettings.begin(), kSettings.end()}))
        return Error::fail("Can't write " + file.string() + ".");
    return Error::success();
}

/** The game's own program, running until the player quits. */
class SimfarmEngine : public Engine {
public:
    SimfarmEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const std::string &farm = _target.resumeSave;
        if (!farm.empty() && std::ranges::count(savedFarms(_target.savePath), farm, &SavedGameInfo::id) == 0)
            return Error::fail("There's no saved farm " + farm + ".");
        if (Error e = makeSettings(_target.savePath))
            return e;
        x86::Win16HostOptions options;
        options.name = "SimFarm";
        options.program = kProgram;
        options.arguments = farm; // it opens one after its title
        options.game = _target.path;
        options.saves = _target.savePath;
        options.controls = controls();
        options.settings = _target.settings;
        if (const auto size = _target.settings.find(kScreenSize); size != _target.settings.end()) {
            if (size->second == "800x600") {
                options.width = 800;
                options.height = 600;
            } else if (size->second == "1024x768") {
                options.width = 1024;
                options.height = 768;
            }
        }
        options.confirmQuit = [this](bool toLauncher) {
            return _sys.confirmQuit(_target.description +
                                        " is still running. Anything since the farm was last saved will be lost.\n\n" +
                                        (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                    toLauncher);
        };
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool hasSound = !audio::startMixerOutput(_sys, mixer);
        if (hasSound) {
            options.mixer = &mixer;
            options.makeSynth = instruments();
        }
        const Error e = x86::runWin16Program(_sys, options);
        if (hasSound)
            _sys.stopAudio();
        return e;
    }

private:
    // What the music plays on: the player's own instruments, or nothing for
    // the FM synthesizer, which plays too if they can't be used.
    audio::MidiPlayer::MakeSynth instruments() {
        audio::MidiPlayer::MakeSynth make;
        const auto file = _target.settings.find(settings::kMidiInstruments);
        if (file == _target.settings.end() || file->second.empty())
            return make;
        if (const Error e = audio::loadInstruments(file->second, make))
            _sys.showError("Music Instruments", e.message + "\n\nThe music plays on Reluva's own instruments instead.");
        return make;
    }

    System &_sys;
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class SimfarmMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "simfarm"; }
    const char *name() const override { return "SimFarm"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return simfarm::planImport(source);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verifyFiles(dir, gameFileChecks(dir)) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const bool known = isKnownRelease(dir);
        return {"SimFarm", "", known ? "1.0c" : "", known ? "English" : ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"README.WRI", "Readme", ""},
                {"SIMFARM.MVB", "User's Manual", ""}, // from the CD
                {"WSIMFARM.HLP", "Help", "the Help menu in the game, or F1"}};
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption instruments{settings::kMidiInstruments,
                               "Music Instruments",
                               "A sound font (.sf2) or DLS file of your own for the music to play on. Left empty, "
                               "Reluva's own instruments, which sound like a sound card of the time.",
                               true,
                               {}};
        instruments.text = true;
        instruments.fileTypes = "sf2;dls";
        return {{kScreenSize,
                 "Screen Size",
                 "The size of the Windows desktop the game's windows are on.",
                 false,
                 {{"640x480", "640x480"}, {"800x600", "800x600"}, {"1024x768", "1024x768"}}},
                instruments};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resume = true;
        caps.manualPause = true;
        caps.fpsRestriction = "The game's own program sets its pace; a shared frame cap hasn't been tested with it.";
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == kGameId && !target.savePath.empty() ? savedFarms(target.savePath)
                                                                    : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? x86::win16Actions(controls()) : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SimfarmEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::simfarm

namespace reluva {

const MetaEngine &simfarmMetaEngine() {
    static const simfarm::SimfarmMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
