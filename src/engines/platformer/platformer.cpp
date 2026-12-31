// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer: an engine of Reluva's own for side-scrolling platform games
// with world maps, made in its level editor (docs/engines/platformer/).
// Its MetaEngine finds a game by its game.ini; its Engine runs the game,
// or the editor, and goes from one to the other. A build without the
// editor (RELUVA_PLATFORMER_EDITOR off) runs the game alone.

#include "engines/engine.h"

#include "audio/mixer.h"
#include "audio/sample_synth.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"
#include "engines/platformer/formats/text_file.h"
#include "engines/platformer/frontend/controls.h"
#include "engines/platformer/frontend/editor_built.h"
#include "engines/platformer/frontend/game.h"

#if RELUVA_PLATFORMER_EDITOR
#include "engines/platformer/editor/editor.h"
#endif

#include <chrono>
#include <system_error>

namespace reluva::platformer {

namespace {

constexpr const char *kGameId = "platformer";
// What the library calls a game of the engine's whose game.ini it can't read.
constexpr const char *kGenericName = "Platformer Game";
constexpr const char *kStartIn = "start_in";

bool readProject(const std::filesystem::path &dir, Project &out) {
    const auto file = fs::findFile(dir, kProjectFile);
    std::string text;
    return file && readText(*file, text, 1u << 20) && isProjectText(text) && !parseProject(text, out);
}

// Whether the game lets its level editor be opened: not when its game.ini says editor=0, nor in a build without
// it. One that can't be read leaves it open, for the game's own error to be shown.
bool editorAllowed(const std::filesystem::path &dir) {
    Project project;
    return kEditorBuilt && (!readProject(dir, project) || project.editor);
}

/** The game running, and its level editor, one after the other as the player asks. */
class PlatformerEngine : public Engine {
public:
    PlatformerEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (Error err = _sys.initGraphics(screenWidth(_target), kScreenH, PixelFormat::kRGBA32))
            return err;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        const audio::MidiPlayer::MakeSynth music = audioOut ? instruments() : audio::MidiPlayer::MakeSynth();
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};

        const auto setting = _target.settings.find(kStartIn);
        bool editing = setting != _target.settings.end() && setting->second == "editor" && _target.resumeSave.empty();
        for (;;) {
            // Read afresh each time: the editor's Game panel can change it.
            if (editing && !editorAllowed(_target.path))
                editing = false;
#if RELUVA_PLATFORMER_EDITOR
            if (editing) {
                Editor editor(_sys, _target, audioOut ? &mixer : nullptr, music);
                if (Error err = editor.open())
                    return err;
                if (editor.run() == Editor::Result::kQuit)
                    return Error::success();
                editing = false;
                continue;
            }
#endif
            if (Error err = _sys.initGraphics(screenWidth(_target), kScreenH, PixelFormat::kRGBA32))
                return err;
            Game game(_sys, _target, audioOut ? &mixer : nullptr, music);
            if (Error err = game.open())
                return err;
            _target.resumeSave.clear();
            if (game.run() == Game::Result::kQuit)
                return Error::success();
            editing = true;
        }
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

/**
 * The engine as the launcher sees it: a game of its own is any folder whose
 * game.ini says so; it runs many, each with its own title.
 */
class PlatformerMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "platformer"; }
    const char *name() const override { return "Platformer"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        Project project;
        if (!readProject(dir, project))
            return {};
        return {{id(), kGameId, project.title, "en", "pc"}};
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return Error::fail("not a game of this engine's");
        const auto file = fs::findFile(dir, kProjectFile);
        std::string text;
        if (!file || !readText(*file, text, 1u << 20))
            return Error::fail("game.ini isn't there");
        Project game;
        if (const Error e = parseProject(text, game))
            return Error::fail("game.ini: " + e.message);
        // Each episode's first level, or the game's.
        for (int i = game.episodes.empty() ? -1 : 0; i < int(game.episodes.size()); ++i) {
            const Project project = episodeProject(game, i);
            const std::string folder = levelsFolder(game, i);
            const auto levels = fs::findDirectory(dir, folder);
            if (!levels || !plainFileName(project.start) || !fs::findFile(*levels, project.start))
                return Error::fail("its first level, " + project.start + ", isn't in " + folder + "/");
            Level level;
            if (const Error e = loadLevel(*fs::findFile(*levels, project.start), level))
                return Error::fail(folder + "/" + project.start + ": " + e.message);
        }
        return Error::success();
    }

    GameTitleInfo titleInfo(const std::string &, const std::filesystem::path &dir) const override {
        Project project;
        GameTitleInfo info;
        info.name = readProject(dir, project) ? project.title : kGenericName;
        return info;
    }

    std::vector<std::string> iconCandidates(const std::string &) const override { return {"icon.png"}; }

    std::vector<GameDocument> documents(const std::string &) const override {
        return {{"readme.txt", "Readme", ""}, {"story.txt", "Story", ""}};
    }

    std::vector<GameOption> options(const std::string &, const std::filesystem::path &dir) const override {
        // A game released without its editor, or a build without one, offers no way into it.
        if (!kEditorBuilt || (!dir.empty() && !editorAllowed(dir)))
            return {};
        GameOption start;
        start.key = kStartIn;
        start.label = "Start In";
        start.tooltip = "Whether the game starts at its title screen or in its level editor.";
        start.choices = {{"game", "Title Screen"}, {"editor", "Level Editor"}};
        return {start};
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption instruments;
        instruments.key = settings::kMidiInstruments;
        instruments.label = "Music Instruments";
        instruments.tooltip = "A sound font (.sf2) or DLS file of your own for the music to play on. Left empty, "
                              "Reluva's own instruments, which sound like a sound card of the time.";
        instruments.text = true;
        instruments.fileTypes = "sf2;dls";
        GameOption shape;
        shape.key = kScreenShapeSetting;
        shape.label = "Screen Shape";
        shape.tooltip = "The genre's 320 x 200, or a picture as tall and wider, 16:9, that shows more of the level "
                        "at the sides.";
        shape.choices = {{"classic", "320x200 (16:10)"}, {kWideScreenShape, "Widescreen 356x200 (16:9)"}};
        return {instruments, shape};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &) const override {
        GameplayCapabilities caps;
        caps.resume = true;
        caps.actionBindings = true;
        // The game has no key settings of its own: the launcher's are its controls.
        caps.nativeControls = NativeControls::kLauncherOnly;
        // Two can play together, the second with keys and a controller of their own.
        caps.localPlayers = 2;
        // Everything moves by ticks of the System clock, which a pause stops.
        caps.manualPause = true;
        caps.maximumSafeFps = 240;
        caps.minimumSafeFps = 30;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        std::vector<SavedGameInfo> saves;
        if (target.savePath.empty())
            return saves;
        Project game;
        readProject(target.path, game);
        for (int slot = 1; slot <= kSaveSlots; ++slot) {
            const std::filesystem::path file = saveFile(target.savePath, slot);
            std::string text;
            Progress p;
            if (!readText(file, text, kMaxSaveBytes) || parseProgress(text, p))
                continue;
            // Only one this game can go on with: its episode, and its level or map in it, still there. One saved
            // without an episode is of the first.
            const int episode = episodeOf(game, p.episode);
            const std::string where = p.level.empty() ? p.map : p.level;
            const auto levels =
                episode != kNoEpisode ? fs::findDirectory(target.path, levelsFolder(game, episode)) : std::nullopt;
            if (!levels || !plainFileName(where) || !fs::findFile(*levels, where))
                continue;
            const std::string named = game.episodes.size() > 1 ? game.episodes[size_t(episode)].shownName() : "";
            int64_t modified = p.saved;
            if (modified == 0) {
                std::error_code ec;
                const auto time = std::filesystem::last_write_time(file, ec);
                if (!ec)
                    modified = std::chrono::duration_cast<std::chrono::seconds>(
                                   (time - std::filesystem::file_time_type::clock::now()) +
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count();
            }
            // The launcher shows the date beside it.
            saves.push_back(
                {"slot" + std::to_string(slot),
                 (p.name.empty() ? "Saved Game" : p.name) + ": " + progressSummary(p, 0, Words::english(), named),
                 modified});
        }
        return saves;
    }

    std::vector<InputAction> inputActions(const std::string &) const override { return controlActions(); }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PlatformerEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::platformer

namespace reluva {

const MetaEngine &platformerMetaEngine() {
    static const platformer::PlatformerMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
