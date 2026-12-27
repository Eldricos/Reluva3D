// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS's MetaEngine, for the DOS games Reluva runs on its DOS machine
// (docs/engines/dos/), and the Engine that starts one's program.

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/dos/fable/fable.h"
#include "engines/dos/host.h"
#include "engines/dos/machine_settings.h"
#include "engines/engine.h"

#include <memory>
#include <string>
#include <vector>

namespace reluva::dos {

namespace {

/** A game's own program on the DOS machine, until the player leaves. */
class DosEngine : public Engine {
public:
    DosEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        HostOptions options;
        if (Error e = machineSettings(_target.settings, options))
            _sys.showError("Music Instruments", e.message + "\n\nThe music plays on Reluva's own instruments instead.");
        if (Error e = fable::hostOptions(_target.path, _target.savePath, options))
            return e;
        options.confirmQuit = [this](bool toLauncher) {
            return _sys.confirmQuit(_target.description +
                                        " is still running. Anything since the game was last saved will be lost.\n\n" +
                                        (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                    toLauncher);
        };
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        if (audioOut)
            options.mixer = &mixer;
        const Error e = runGame(_sys, options);
        if (audioOut)
            _sys.stopAudio();
        return e;
    }

private:
    System &_sys;
    GameTarget _target;
};

/** The engine as the launcher sees it. */
class DosMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "dos"; }
    const char *name() const override { return "DOS"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<GameOption> engineOptions() const override { return machineOptions(); }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return fable::detect(dir); }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == fable::kGameId ? fable::missingParts(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return fable::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return fable::addToImport(plan, source, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != fable::kGameId)
            return Error::fail("DOS doesn't know the game " + gameId + ".");
        return fable::verifyGameFiles(dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != fable::kGameId)
            return {};
        const bool known = !fable::detect(dir).empty();
        return {"Fable", "", known ? "1.00E" : "", known ? "English" : ""};
    }

    // FABLE.EXE, a DOS program, has none; the CD's Windows program and its
    // autorun program have the game's, and the import copies them into CD/.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != fable::kGameId)
            return {};
        const std::string cd = std::string(fable::kCdFolder) + "/";
        return {cd + "FABLE.EXW", cd + "AUTORUN.EXE"};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != fable::kGameId)
            return caps;
        // It has no key set-up of its own: the keys and the mouse go to it as they are.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "The game loads its saves only from its own menu, with Restore Game.";
        caps.pauseRestriction = "Pausing with Pause/Break hasn't been checked with the game's own program yet; it "
                                "pauses when its window loses focus.";
        caps.fpsRestriction = "The game's own program sets its pace, by the machine's timer and the VGA's retrace.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<DosEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::dos

namespace reluva {

const MetaEngine &dosMetaEngine() {
    static const dos::DosMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
