// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine, which so far has the menus.

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/zero/swbf/detection.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/loading.h"
#include "engines/zero/swbf/shell.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace reluva::zero {

namespace {

// The longest a frame may take the menus on by: after a pause they go on
// from where they were.
constexpr float kLongestFrame = 0.1f;
// A mission's script is named for its map and what's played there: "nab1c".
constexpr size_t kMapName = 4;

/**
 * The game running: its menus, and the loading screen of a map they choose.
 */
class ZeroEngine : public Engine {
public:
    ZeroEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const auto data = fs::findDirectory(_target.path, swbf::kDataFolder);
        if (!data)
            return Error::fail("No " + std::string(swbf::kDataFolder) + " in " + _target.path.string());
        Catalog catalog;
        if (Error err = catalog.open(*data))
            return err;
        gfx::Renderer3D *renderer = nullptr;
        if (Error err = _sys.init3D(swbf::kShellWidth, swbf::kShellHeight, renderer))
            return err;
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, !audio::startMixerOutput(_sys, mixer)};
        _sys.setMouseCursorVisible(false);
        _sys.setTextInput(true);
        auto shell =
            std::make_unique<swbf::Shell>(*renderer, mixer, catalog, swbf::ShellState(*data, _target.savePath));
        if (Error err = shell->start())
            return err;
        std::unique_ptr<swbf::LoadingScreen> loading;
        uint64_t last = _sys.getMillis();
        while (!shell->isLeaving()) {
            Event event;
            while (_sys.pollEvent(event)) {
                if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (!loading)
                    shell->handle(event);
            }
            const uint64_t now = _sys.getMillis();
            const float seconds = std::min(float(now - last) / 1000, kLongestFrame);
            last = now;
            if (loading) {
                loading->update(seconds);
                shell->sounds().update(seconds);
            } else {
                shell->update(seconds);
            }
            if (Error err = loading ? loading->draw() : shell->draw())
                return err;
            if (!loading && shell->isEntering()) {
                loading = std::make_unique<swbf::LoadingScreen>(
                    *renderer, shell->sounds(), catalog, shell->missions().front().map.substr(0, kMapName),
                    [&shell](const std::string &key) { return shell->localize(key); });
            } else if (loading && loading->isOver()) {
                // As far as it goes: back to the menus, as after a battle.
                loading.reset();
                swbf::ShellState state = shell->leave();
                state.error = swbf::kNoticeError;
                state.errorText = u"Maps can't be played in Reluva yet.";
                shell.reset();
                shell = std::make_unique<swbf::Shell>(*renderer, mixer, catalog, std::move(state));
                if (Error err = shell->start())
                    return err;
            }
            _sys.delayMillis(1);
        }
        return Error::success();
    }

private:
    System &_sys;
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a ZeroEngine to run one.
 */
class ZeroMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "zero"; }
    const char *name() const override { return "Zero"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return swbf::detectGame(id(), dir);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &) const override {
        return gameId == swbf::kGameId ? swbf::missingParts(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return swbf::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return swbf::addToImport(plan, source, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return swbf::verifyGameFiles(gameId, dir);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == swbf::kGameId ? std::vector<std::string>{"GameData/Battlefront.exe", "LaunchBF.exe"}
                                       : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != swbf::kGameId)
            return title;
        title.name = swbf::kName;
        if (!detectFromTable(id(), swbf::variants(), dir).empty()) {
            title.version = "1.0";
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != swbf::kGameId)
            return {};
        return {{"Install/docs/english/readme.txt", "Readme", ""},
                {"Install/docs/english/trouble.rtf", "Troubleshooting Guide", ""},
                {"Install/docs/english/license.txt", "License", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != swbf::kGameId)
            return caps;
        const std::string unplayable = std::string(swbf::kName) + "'s maps can't be played yet.";
        caps.resumeRestriction = unplayable;
        caps.pauseRestriction = unplayable;
        caps.fpsRestriction = unplayable;
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ZeroEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::zero

namespace reluva {

const MetaEngine &zeroMetaEngine() {
    static const zero::ZeroMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
