// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// SimFarm's MetaEngine, and the Engine that starts its program.

#include "audio/mixer.h"
#include "common/settings.h"
#include "common/stream.h"
#include "emulation/x86/win16_host.h"
#include "engines/engine.h"
#include "engines/simfarm/detection.h"

#include <string_view>

namespace reluva::simfarm {

namespace {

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
        if (Error e = makeSettings(_target.savePath))
            return e;
        x86::Win16HostOptions options;
        options.name = "SimFarm";
        options.program = kProgram;
        options.game = _target.path;
        options.saves = _target.savePath;
        options.settings = _target.settings;
        options.confirmQuit = [this](bool toLauncher) {
            return _sys.confirmQuit(_target.description +
                                        " is still running. Anything since the farm was last saved will be lost.\n\n" +
                                        (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                    toLauncher);
        };
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool hasSound = !audio::startMixerOutput(_sys, mixer);
        if (hasSound)
            options.mixer = &mixer;
        const Error e = x86::runWin16Program(_sys, options);
        if (hasSound)
            _sys.stopAudio();
        return e;
    }

private:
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

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "The game loads its farms only from its own menus, not as it starts.";
        caps.pauseRestriction = "Pausing hasn't been tested with this game yet; its own Speed menu has Pause.";
        caps.fpsRestriction = "The game's own program sets its pace; a shared frame cap hasn't been tested with it.";
        return caps;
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
