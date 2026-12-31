// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director: the engine's MetaEngine (its name, the releases it recognises,
// what the launcher says of each, making an Engine to run one) and its
// Engine.

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/director/battlegammon/corrections.h"
#include "engines/director/battlegammon/rules.h"
#include "engines/director/battlegammon/saved_games.h"
#include "engines/director/detection.h"
#include "engines/director/player/player.h"
#include "engines/engine.h"

#include <algorithm>
#include <random>
#include <utility>

namespace reluva::director {

namespace {

// Battlegammon's Start.dxr does nothing but go to this one.
const char *const kFirstMovie = "Battlegammon";

/** The game running, until the player quits. */
class DirectorEngine : public Engine {
public:
    DirectorEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        audio::Mixer mixer(_sys.audioRate());
        PlayerSetup setup;
        if (!_target.resumeSave.empty()) {
            const std::vector<SavedGameInfo> saves = battlegammon::savedGames(_target.savePath);
            if (std::none_of(saves.begin(), saves.end(),
                             [&](const SavedGameInfo &save) { return save.id == _target.resumeSave; }))
                return Error::fail("The saved game " + _target.resumeSave + " can't be opened.");
            setup.beginning = battlegammon::continueFrom(_target.resumeSave);
        }
        setup.settings = _target.settings;
        setup.folder = _target.path;
        setup.saves = _target.savePath;
        setup.title = _target.description;
        setup.masterVolume = settings::volume(_target.settings, settings::kMasterVolume);
        setup.seed = std::random_device{}();
        mixer.setMasterVolume(setup.masterVolume);
        battlegammon::Rules rules(_target.path, _target.savePath, [] { return std::random_device{}(); });
        setup.libraries = {&rules};
        setup.corrections = battlegammon::corrections();
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        setup.mixer = heard ? &mixer : nullptr;
        const Error err = play(std::move(setup));
        if (heard)
            _sys.stopAudio();
        return err;
    }

private:
    Error play(PlayerSetup setup) {
        Player player(_sys, std::move(setup));
        if (Error err = player.open(kFirstMovie))
            return err;
        const Stage &stage = player.score().movie().stage();
        if (Error err = _sys.initGraphics(stage.width, stage.height, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        player.run();
        return Error::success();
    }

    System &_sys;
    GameTarget _target;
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
        caps.actionBindings = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resume = true;
        // The score, the films and the scripts' waits go by the clock, which the pause stops, and the sound with it.
        caps.manualPause = true;
        // The score's fastest frames are 30 a second, and what scripts move keeps its speed at any rate.
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 240;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == kBattlegammonId && !target.savePath.empty() ? battlegammon::savedGames(target.savePath)
                                                                            : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kBattlegammonId ? Input::actions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<DirectorEngine>(system, target);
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
