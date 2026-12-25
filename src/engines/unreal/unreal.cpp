// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Unreal Engine 1: games built on Epic's first Unreal engine, starting
// with Star Trek: Deep Space Nine - The Fallen (docs/engines/unreal/).
//
// The game starts as the original does: its intro movie, then the level
// its .ini names to start in ([URL] LocalMap), played. The data viewer,
// with every level and the game's files, is in pages/viewer.cpp.

#include "audio/mixer.h"
#include "common/achievements.h"
#include "common/config.h"
#include "common/native_binding_sync.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/unreal/formats/package.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/game/native_bindings.h"
#include "engines/unreal/game/play_files.h"
#include "engines/unreal/game/story_progress.h"
#include "engines/unreal/games.h"
#include "engines/unreal/render/level_view.h"
#include "engines/unreal/ui/movie.h"
#include "engines/unreal/vm/vm_level.h"

#include <array>
#include <fstream>
#include <memory>
#include <sstream>

namespace reluva {

namespace {

using namespace unreal;

constexpr int kScreenW = 640;
constexpr int kScreenH = 480;

// The level the game starts in: its own .ini's LocalMap, else the one the
// install shipped with (Default.ini, which the original copies to make it).
// Played fairly, always that: the .ini could name a story's last level.
std::string startMap(const PackageSet &packages, bool fair) {
    const std::filesystem::path shipped = packages.iniFile().parent_path() / "Default.ini";
    for (const std::filesystem::path &file : {fair ? shipped : packages.iniFile(), shipped}) {
        std::ifstream in(file, std::ios::binary);
        if (!in)
            continue;
        std::stringstream text;
        text << in.rdbuf();
        std::string map = iniValue(text.str(), "URL", "LocalMap");
        if (!map.empty())
            return map;
    }
    return {};
}

class UnrealEngine : public Engine {
public:
    UnrealEngine(System &system, GameTarget target, const GameInfo &game)
        : _sys(system), _target(std::move(target)), _game(game) {}

    Error run() override {
        std::vector<std::string> warnings;
        if (Error err = _packages.open(_target.path, _game.iniName, &warnings))
            return err;
        const bool fair = _target.achievements && _target.achievements->play() == achievements::Play::kFair;
        const std::string map = startMap(_packages, fair);
        if (map.empty() && _target.resumeSave.empty())
            return Error::fail("The game's .ini names no level to start in ([URL] LocalMap)");

        if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
            return err;
        _screen.create(kScreenW, kScreenH, PixelFormat::kRGBA32);

        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioOff { // stops the output before the mixer goes
            System &sys;
            ~AudioOff() { sys.stopAudio(); }
        } audioOff{_sys};

        ViewContext ctx{_sys, _screen, _packages, _game, warnings, audioOut ? &mixer : nullptr};
        if (!_target.savePath.empty()) {
            ctx.saveFolder = _target.savePath / "Saves";
            ctx.configFolder = _target.savePath / "Config";
        }
        ctx.gameFolder = _target.path;
        ctx.achievements = _target.achievements;

        // The intro first, while there's one; Esc, Space or Enter skip it.
        MoviePlayer movies(ctx);
        if (_target.resumeSave.empty() && movies.count() > 0) {
            movies.activate();
            if (movies.play("intro.avi"))
                while (movies.playing()) {
                    Event ev;
                    while (_sys.pollEvent(ev)) {
                        if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                            return Error::success();
                        movies.handleEvent(ev);
                    }
                    movies.update(_sys.getMillis());
                    _sys.updateScreen(_screen);
                    _sys.delayMillis(5);
                }
            movies.deactivate();
            if (Error err = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kRGBA32))
                return err;
        }

        auto settings = _target.settings;
        if (synchronizing())
            synchronize(true, ctx.configFolder, settings);
        struct SyncOnExit { // after the level, however play ends
            UnrealEngine &engine;
            const std::filesystem::path &folder;
            ~SyncOnExit() {
                if (engine.synchronizing()) {
                    BindingSettings unused;
                    engine.synchronize(false, folder, unused);
                }
            }
        } syncOnExit{*this, ctx.configFolder};
        LevelView level(ctx);
        level.setGame(true);
        if (_target.gameId == "ds9fallen")
            level.configureInput(settings);
        if (level.count() == 0)
            return Error::fail("No maps are available");
        level.activate();
        if (_target.resumeSave.empty()) {
            level.travel(map);
        } else if (Error err = level.resumeLocalSave(_target.resumeSave)) {
            return err;
        }
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type == EventType::kKeyDown && ev.key == key::kEscape && !level.ownsKey(ev.key))
                    return Error::success();
                level.handleEvent(ev);
            }
            level.update(_sys.getMillis());
            _sys.updateScreen(_screen);
        }
    }

private:
    using BindingSettings = input::BindingSettings;

    // Two-way synchronization with The Fallen's own controls, opted into
    // per target, with a folder of its own settings to write.
    bool synchronizing() const {
        return !_synchronizationBlocked && _target.gameId == "ds9fallen" && _target.bindingConfig &&
               !_target.savePath.empty() && _target.bindingConfig->get(_target.target, "native_binding_sync") == "1";
    }

    // One synchronization as play starts (`entering`) or ends. A fresh VM
    // reads the settings each time, as the level's own wrote them. Starting,
    // `settings` loses the bindings the game's own now holds.
    void synchronize(bool entering, const std::filesystem::path &configFolder, BindingSettings &settings) {
        Vm vm(_packages);
        vm.setConfigFolder(configFolder);
        const VmClass *console = vm.findClass("Console");
        FallenBindingAdapter native(
            vm, [&](int code) { return console ? consoleInputKeyName(vm, console, code) : std::string(); },
            LevelView::nativeExpressions());
        const auto actions = LevelView::inputActions();
        Config &config = *_target.bindingConfig;
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        native.preferOrder(launcher.readBindings());
        if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering,
                                              _synchronizationBlocked) ||
            !entering)
            return;
        settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    }

    System &_sys;
    GameTarget _target;
    bool _synchronizationBlocked = false;
    const GameInfo &_game;
    PackageSet _packages;
    Surface _screen;
};

// An MP3 starts with an ID3 tag or a frame's sync bits.
std::string mp3Test(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    std::array<unsigned char, 3> head{};
    in.read(reinterpret_cast<char *>(head.data()), head.size());
    if (in.gcount() == 3 &&
        ((head[0] == 'I' && head[1] == 'D' && head[2] == '3') || (head[0] == 0xff && (head[1] & 0xe0) == 0xe0)))
        return {};
    return "isn't an MP3";
}

class UnrealMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "unreal"; }
    const char *name() const override { return "Unreal Engine 1"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "ds9fallen" ? std::vector<std::string>{"System/DS9.exe"} : std::vector<std::string>{};
    }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return unreal::detect(id(), dir);
    }

    // The language comes from detection. The release detection knows is
    // 1.0, the version its setup records (games/ds9fallen/README.md).
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const unreal::GameInfo *game = unreal::findGame(gameId);
        return {game ? game->name : "", "", unreal::knownRelease(gameId, dir) ? "1.0" : "", ""};
    }

    // The release notes setup installs and puts on the Start menu.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "ds9fallen")
            return {};
        return {{"Help/help.htm", "Release Notes", ""}};
    }

    // The release's files, then each package in the folders the game's
    // [Core.System] Paths name by default, opened as far as its tables.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        const auto package = opensTest<unreal::Package>();
        std::vector<FileCheck> checks = unreal::releaseFiles(gameId, dir);
        for (const auto &[folder, extensions] :
             std::vector<std::pair<const char *, std::vector<std::string>>>{{"System", {".u"}},
                                                                            {"Maps", {".unr", ".dsm"}},
                                                                            {"Textures", {".utx"}},
                                                                            {"Sounds", {".uax"}},
                                                                            {"Music", {".umx"}}})
            for (auto &check : filesIn(dir, folder, extensions, package))
                checks.push_back(std::move(check));
        // Not every placeholder Sound has a track, so a missing one can't
        // be told from one there never was; those found are checked.
        for (auto &check : filesIn(dir, "mp3", {".mp3"}, mp3Test))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "ds9fallen";
        if (caps.actionBindings)
            caps.nativeControls = NativeControls::kSynced;
        caps.resume = caps.actionBindings;
        caps.manualPause = caps.actionBindings;
        caps.minimumSafeFps = 60;
        caps.maximumSafeFps = caps.actionBindings ? 120 : 0;
        if (caps.actionBindings) {
            caps.joystickEventMode = JoystickEventMode::kRaw;
        } else {
            caps.resumeRestriction = "Continue Game has only been checked with The Fallen.";
            caps.pauseRestriction = "Pause has only been checked with The Fallen.";
            caps.fpsRestriction = "The frame rate cap has only been checked with The Fallen.";
        }
        if (gameId == "ds9fallen")
            caps.achievementFacts = unreal::StoryProgress::facts();
        else
            caps.achievementsRestriction = "They have only been made for The Fallen.";
        return caps;
    }

    std::vector<std::string> fairPlayProblems(const GameTarget &target) const override {
        const GameInfo *game = findGame(target.gameId);
        unreal::PackageSet packages;
        if (!game || target.gameId != "ds9fallen")
            return MetaEngine::fairPlayProblems(target);
        if (Error err = packages.open(target.path, game->iniName))
            return {err.message + "."};
        return alteredPlayFiles(unreal::playFiles(packages), unreal::playReleases());
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        std::vector<SavedGameInfo> out;
        if (!gameplayCapabilities(target.gameId).resume || target.savePath.empty())
            return out;
        for (const auto &save : ScriptLevel::localResumeSaves(target.savePath / "Saves"))
            out.push_back({save.file.filename().string(), save.description, save.time});
        return out;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings ? LevelView::inputActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        const GameInfo *game = findGame(target.gameId);
        if (!game)
            game = &games().back(); // the unidentified game
        return std::make_unique<UnrealEngine>(system, target, *game);
    }
};

} // namespace

const MetaEngine &unrealMetaEngine() {
    static const UnrealMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
