// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Jedi engine's MetaEngine: what the launcher knows of its games; and
// the Engine that starts them.

#include "audio/mixer.h"
#include "audio/sample_synth.h"
#include "common/config.h"
#include "common/detection.h"
#include "common/fs.h"
#include "common/native_binding_sync.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/jedi/detection.h"
#include "engines/jedi/game/control_list.h"
#include "engines/jedi/game/control_sync.h"
#include "engines/jedi/game/cut_scenes.h"
#include "engines/jedi/game/extras.h"
#include "engines/jedi/game/front_end.h"
#include "engines/jedi/game/player_files.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/menus/menu_pad.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::jedi {

namespace {

// The setting for the file with the player's own levels.
constexpr const char *kOwnLevels = "own_levels";

// The launcher's name for an agent as a save: their place in the file, from 1.
std::string agentSave(size_t place) {
    return (place < 9 ? "agent-0" : "agent-") + std::to_string(place + 1);
}

/** The agent a save is of, if there's one like that. */
Agent *agentOf(const std::string &save, Agents &agents) {
    for (size_t i = 0; i < agents.size(); ++i)
        if (!agents[i].empty() && save == agentSave(i))
            return &agents[i];
    return nullptr;
}

/** A game's files at `source`: a CD's DARK folder, an installed copy, or folders that hold either. */
std::vector<std::filesystem::path> findCopies(const std::filesystem::path &source) {
    std::vector<std::filesystem::path> places = {source};
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(source, ec))
        if (entry.is_directory(ec))
            places.push_back(entry.path());
    std::ranges::stable_sort(places.begin() + 1, places.end(), {},
                             [](const std::filesystem::path &place) { return fs::toLower(place.filename().string()); });
    std::vector<std::filesystem::path> copies;
    for (const std::filesystem::path &place : places) {
        const auto dark = place == source ? std::nullopt : fs::findDirectory(place, "DARK");
        for (const auto &folder : {std::optional(place), dark})
            if (folder && !detectGame("", *folder).empty())
                copies.push_back(*folder);
    }
    return copies;
}

/** Says of a plan what it is, and what it still lacks. */
void describe(ImportPlan &plan) {
    const Lack lack = lackOf([&plan](const std::string &name) {
        return std::ranges::any_of(
            plan.files, [&name](const ImportPlan::File &file) { return fs::toLower(file.to) == fs::toLower(name); });
    });
    plan.incomplete.clear();
    plan.notes = {"The whole game, cut scenes too."};
    if (lack == Lack::kNeeded) {
        plan.notes = {"An installed copy that leaves most of the game on its CD: add the CD too."};
        plan.incomplete = "Add the game's CD, or a copy of it, to import it: its levels are only there.";
    } else if (lack == Lack::kCutScenes) {
        plan.notes = {"The game without all its cut scenes, which are on its CD: add the CD for those too."};
    }
}

/** Adds what there is of the game at `source`; false if there's nothing new. */
bool addCopies(ImportPlan &plan, const std::string &engineId, const std::filesystem::path &source) {
    size_t added = 0;
    for (const std::filesystem::path &copy : findCopies(source)) {
        const size_t files = addFolderToImport(plan, copy);
        // The release is told by the levels.
        if (files != 0 && (plan.game.gameId.empty() || lackOf(copy) != Lack::kNeeded))
            plan.game = detectGame(engineId, copy).front();
        added += files;
    }
    describe(plan);
    return added != 0;
}

/** The game. */
class JediEngine : public Engine {
public:
    JediEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        GameFiles files;
        if (Error err = open(files))
            return err;
        const ScreenSize size = screenSizeOf(_target.settings);
        if (Error err = _sys.initGraphics(size.w(), size.h(), PixelFormat::kCLUT8))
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
    // With the player's own levels, or without them if they can't be read.
    Error open(GameFiles &files) {
        const auto file = _target.settings.find(kOwnLevels);
        if (file == _target.settings.end() || file->second.empty())
            return files.open(_target.path);
        GameFiles::Places places;
        places.playerGob = file->second;
        const Error e = files.open(_target.path, places);
        if (!e)
            return e;
        _sys.showError("Your Own Levels", e.message + "\n\nThe game starts with its own levels instead.");
        return files.open(_target.path);
    }

    Error play(const GameFiles &files, audio::Mixer *mixer) {
        CutScenes scenes(_sys, files, mixer, mixer ? instruments() : audio::MidiPlayer::MakeSynth(),
                         screenSizeOf(_target.settings));
        if (Error err = scenes.open())
            return err;
        bool isBlocked = false;
        synchronizeControls(true, isBlocked);
        PlayerFiles player(_target.path, _target.savePath);
        player.read();
        const Agent *const agent = agentOf(_target.resumeSave, player.agents);
        if (!_target.resumeSave.empty() && !agent)
            return Error::fail("The agent to go on with isn't in the game's list any more.");
        scenes.setBindings(_target.settings);
        FrontEnd frontEnd(_sys, files, scenes, player, mixer, _target.settings);
        if (Error err = frontEnd.open())
            return err;
        frontEnd.run(agent ? std::optional(size_t(agent - player.agents.data())) : std::nullopt);
        synchronizeControls(false, isBlocked);
        return Error::success();
    }

    // Keeps JEDI.CFG's keys and buttons and the launcher's in step, where the
    // player has asked for it. As the game starts, those that are alike are
    // then the game's to read.
    void synchronizeControls(bool isStarting, bool &isBlocked) {
        if (isBlocked || !_target.bindingConfig || _target.savePath.empty() ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
            return;
        Config &config = *_target.bindingConfig;
        const std::vector<input::Action> actions = controlActions();
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        SettingsBindingAdapter game(_target.path, _target.savePath);
        game.preferBindings(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, _target.target, actions, game, isStarting, isBlocked) ||
            !isStarting)
            return;
        _target.settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(_target.settings, launcher.readBaseline(invalid), game.readBindings());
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

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        if (gameId != kDarkForces || lackOf(dir) != Lack::kNeeded)
            return {};
        return "This copy of Dark Forces leaves its levels, or other files it can't do without, on its CD.";
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kDarkForces || lackOf(dir) != Lack::kCutScenes)
            return {};
        return "Some of the cut scenes are missing: this copy leaves them on its CD. The game goes on without them. "
               "To have them, copy the LFD folder from the CD's DARK folder into this one.";
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        ImportPlan plan;
        plan.addPatchLabel.clear();
        plan.addFolderLabel = "Add CD or Installed Game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the folder it was installed to";
        if (!addCopies(plan, id(), source))
            return {};
        return {std::move(plan)};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        if (plan.game.gameId != kDarkForces || findCopies(file).empty()) {
            message = "not Dark Forces' CD, nor a folder it was installed to";
            return false;
        }
        if (!addCopies(plan, id(), file)) {
            message = "its files are being copied already";
            return false;
        }
        return true;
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
                               {},
                               true,
                               "sf2;dls"};
        GameOption levels{kOwnLevels,
                          "Your Own Levels",
                          "A .gob file with missions made by players, which the game takes before its own, as with "
                          "-u on its command line. Left empty, the game's own.",
                          true,
                          {},
                          true,
                          "gob"};
        std::vector<GameOption> options = extraOptions();
        options.insert(options.end(), {instruments, levels});
        return options;
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kDarkForces)
            return caps;
        caps.resume = true;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kSynced;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.manualPause = true;
        // The game's frames are never shorter than 2 ticks, 73 a second, and
        // play the same as slow as these (systems/moving.md); more pictures
        // are only between them.
        caps.minimumSafeFps = 15;
        caps.maximumSafeFps = 360;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        std::vector<InputAction> actions;
        if (gameId == kDarkForces) {
            actions = controlActions();
            std::ranges::move(menuActions(), std::back_inserter(actions));
        }
        return actions;
    }

    // An agent goes on with the mission they're at; the game saves nothing in between.
    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        std::vector<SavedGameInfo> saves;
        if (target.gameId != kDarkForces)
            return saves;
        PlayerFiles player(target.path, target.savePath);
        player.read();
        for (size_t i = 0; i < player.agents.size(); ++i)
            if (const Agent &agent = player.agents[i]; !agent.empty())
                saves.push_back({agentSave(i), agent.name() + ", mission " + std::to_string(agent.mission()),
                                 player.agentsWritten()});
        return saves;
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
