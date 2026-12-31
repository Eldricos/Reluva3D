// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director: the engine's MetaEngine (its name, the releases it recognises,
// what the launcher says of each, making an Engine to run one) and its
// Engine. Scripts aren't run yet, so it plays Battlegammon's opening and
// stays at the menu.

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/director/detection.h"
#include "engines/director/stage/score_player.h"
#include "engines/engine.h"

namespace reluva::director {

namespace {

const char *const kNotPlayed = "Battlegammon isn't played yet beyond its opening";

// Battlegammon's Start.dxr does nothing but go to this one.
const char *const kFirstMovie = "Battlegammon.dxr";
// Its frame's script stays there until a button is clicked.
const char *const kMenu = "Start";

/** The game running, until the player quits. */
class DirectorEngine : public Engine {
public:
    DirectorEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const std::optional<std::filesystem::path> file = fs::findFile(_target.path, kFirstMovie);
        if (!file)
            return Error::fail(std::string(kFirstMovie) + " isn't there");
        ScorePlayer player;
        if (Error err = player.open(*file, _target.path / "AVI"))
            return Error::fail(std::string(kFirstMovie) + " " + err.message);
        const Stage &stage = player.movie().stage();
        if (Error err = _sys.initGraphics(stage.width, stage.height, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        player.setMixer(heard ? &mixer : nullptr);
        play(player);
        player.stop();
        if (heard)
            _sys.stopAudio();
        return Error::success();
    }

private:
    void play(ScorePlayer &player) {
        const std::optional<int> menu = player.labelled(kMenu);
        bool told = false;
        player.start(_sys.getMillis());
        while (!left()) {
            if (menu && player.frame() == *menu) {
                player.goTo(*menu);
                if (!told)
                    log::warning("director: scripts aren't run yet, so the menu doesn't answer");
                told = true;
            }
            player.goOn(_sys.getMillis());
            for (const std::string &text : player.takeReports())
                log::warning("director: %s", text.c_str());
            _sys.updateScreen(player.screen());
            _sys.delayMillis(1);
        }
    }

    bool left() {
        Event event;
        while (_sys.pollEvent(event))
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                return true;
        return false;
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
        caps.resumeRestriction = kNotPlayed;
        caps.pauseRestriction = kNotPlayed;
        caps.fpsRestriction = kNotPlayed;
        return caps;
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
