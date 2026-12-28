// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Unreal Engine 1: games built on Epic's first Unreal engine, starting
// with Star Trek: Deep Space Nine - The Fallen (docs/engines/unreal/).
//
// The game starts as the original does: its intro movie, then the level
// its .ini names to start in ([URL] LocalMap), played. The data viewer,
// with every level and the game's files, is in pages/viewer.cpp.

#include "audio/mixer.h"
#include "common/content_script.h"
#include "common/log.h"
#include "common/config.h"
#include "common/native_binding_sync.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/unreal/content.h"
#include "engines/unreal/formats/package.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/game/native_bindings.h"
#include "engines/unreal/games.h"
#include "engines/unreal/render/level_view.h"
#include "engines/unreal/translation.h"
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
std::string startMap(const PackageSet &packages) {
    std::vector<std::filesystem::path> files{packages.iniFile()};
    if (auto defaults = packages.files().find("System/Default.ini"))
        files.push_back(*defaults);
    for (const std::filesystem::path &file : files) {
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
        // A mod profile's folders over the game's, its scripts run first.
        std::vector<ContentFolderLayer> layers;
        std::vector<std::string> unmet;
        std::vector<std::string> printed;
        if (Error err = startContent(_target, _game, layers, &unmet, &printed))
            return err;
        for (const std::string &line : unmet)
            log::warning("Mod profile: %s", line.c_str());
        for (const std::string &line : printed)
            log::warning("Mod script, %s", line.c_str());
        // A translation's files, written where the profile keeps its own,
        // read over the mods'. Without a profile's, the tools name a pack.
        const auto pack = _target.settings.find("translation-pack");
        if (_target.content || pack != _target.settings.end()) {
            std::vector<std::string> told;
            const std::filesystem::path folder =
                (_target.savePath.empty() ? std::filesystem::temp_directory_path() / "reluva-unreal"
                                          : _target.savePath / ".reluva-cache") /
                "translation";
            const std::filesystem::path packFolder = pack == _target.settings.end() ? "" : pack->second;
            if (Error err = unreal::translateFiles(GameFiles(_target.path, layers), _target.content.get(), packFolder,
                                                   folder, layers, &told))
                return err;
            for (const std::string &line : told)
                log::warning("%s", line.c_str());
        }
        std::vector<std::string> warnings;
        if (Error err = _packages.open(GameFiles(_target.path, std::move(layers)), _game.iniName, &warnings))
            return err;
        const std::string map = startMap(_packages);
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
                                              _synchronizationBlocked, configFolder) ||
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

    // Mods are folders of files read over the game's: it has no mods of its
    // own to switch between, and no program of its own runs. Translations
    // are written over its text files (T12).
    ContentSupport contentSupport() const override { return {true, false, true}; }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        if (target.gameId != "ds9fallen")
            return Error::fail("This game can't show a translation yet");
        if (Error e = unreal::releaseFiles(target.path, over, files))
            return e;
        adapter = unreal::translationAdapter();
        return Error::success();
    }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return unreal::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        return unreal::contentLayout(gameOf(target), target.path);
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        return game;
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return scriptLimits(); }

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
        return caps;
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
        return std::make_unique<UnrealEngine>(system, target, gameOf(target));
    }

private:
    static const GameInfo &gameOf(const GameTarget &target) {
        const GameInfo *game = findGame(target.gameId);
        return game ? *game : games().back(); // the unidentified game
    }
};

} // namespace

const MetaEngine &unrealMetaEngine() {
    static const UnrealMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
