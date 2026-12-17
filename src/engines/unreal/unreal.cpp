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
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/unreal/content.h"
#include "engines/unreal/formats/package_set.h"
#include "engines/unreal/games.h"
#include "engines/unreal/render/level_view.h"
#include "engines/unreal/ui/movie.h"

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
        std::vector<std::string> warnings;
        if (Error err = _packages.open(GameFiles(_target.path, std::move(layers)), _game.iniName, &warnings))
            return err;
        const std::string map = startMap(_packages);
        if (map.empty())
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
        if (movies.count() > 0) {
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

        LevelView level(ctx);
        level.setGame(true);
        level.activate();
        level.travel(map);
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
    System &_sys;
    GameTarget _target;
    const GameInfo &_game;
    PackageSet _packages;
    Surface _screen;
};

class UnrealMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "unreal"; }
    const char *name() const override { return "Unreal Engine 1"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return unreal::detect(id(), dir);
    }

    // Mods are folders of files read over the game's: it has no mods of its
    // own to switch between, and no program of its own runs.
    ContentSupport contentSupport() const override { return {true, false}; }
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
