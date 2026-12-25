// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's MetaEngine: what the launcher knows of its games; and
// the Engine that starts them. The missions don't play yet
// (docs/engines/jedi/games/darkforces/PLAN.md).

#include "audio/mixer.h"
#include "audio/sample_synth.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/jedi/detection.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/front_end.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/game_files.h"

namespace reluva::jedi {

namespace {

constexpr const char *kNotYet = "The missions can't be played in Reluva yet, only what comes before them.";

/** The game, up to its missions. */
class JediEngine : public Engine {
public:
    JediEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        GameFiles files;
        if (Error err = files.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8))
            return err;
        _sys.setWindowTitle("Star Wars: Dark Forces");
        _sys.setMouseCursorVisible(false);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool hasSound = !audio::startMixerOutput(_sys, mixer);
        const Error err = play(files, hasSound ? &mixer : nullptr);
        if (hasSound)
            _sys.stopAudio();
        return err;
    }

private:
    Error play(const GameFiles &files, audio::Mixer *mixer) {
        CutScenes scenes(_sys, files, mixer, mixer ? instruments() : audio::MidiPlayer::MakeSynth());
        if (Error err = scenes.open())
            return err;
        PlayerFiles player(_target.path, _target.savePath);
        player.read();
        FrontEnd frontEnd(_sys, files, scenes, player);
        if (Error err = frontEnd.open())
            return err;
        frontEnd.run();
        return Error::success();
    }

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
class JediMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "jedi"; }
    const char *name() const override { return "Jedi"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kDarkForces ? verifyGame(dir) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    // A DOS program holds no icon, so the launcher draws one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kDarkForces ? std::vector<std::string>{"DARK.EXE"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kDarkForces)
            return {};
        return {"Star Wars: Dark Forces", "", programVersion(dir), isKnownRelease(dir) ? "English" : ""};
    }

    // Both are beside the program in the digital edition; the CD has only the
    // readme, outside the game's folder.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kDarkForces)
            return {};
        return {{"Manual.pdf", "Manual (PDF)", ""}, {"README.TXT", "Readme", ""}};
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
        return {instruments};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kDarkForces)
            return caps;
        caps.resumeRestriction = kNotYet;
        caps.pauseRestriction = kNotYet;
        caps.fpsRestriction = kNotYet;
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<JediEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::jedi

namespace reluva {

const MetaEngine &jediMetaEngine() {
    static const jedi::JediMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
