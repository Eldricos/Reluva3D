// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine: the menus, and the battles
// they lead to.

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/zero/swbf/battle_game.h"
#include "engines/zero/swbf/detection.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/loading.h"
#include "engines/zero/swbf/shell.h"

#include <algorithm>
#include <deque>
#include <memory>
#include <utility>

namespace reluva::zero {

namespace {

// The longest a frame may take what's shown on by: after a pause it goes on
// from where it was.
constexpr float kLongestFrame = 0.1f;
// A mission's script is named for its map and what's played there: "nab1c".
constexpr size_t kMapName = 4;

/** The game running: its menus, the loading screen of a map they choose, and the battle there. */
class ZeroEngine : public Engine {
public:
    ZeroEngine(System &system, const GameTarget &target) : _sys(system), _target(target), _mixer(system.audioRate()) {}

    Error run() override {
        const auto data = fs::findDirectory(_target.path, swbf::kDataFolder);
        if (!data)
            return Error::fail("No " + std::string(swbf::kDataFolder) + " in " + _target.path.string());
        if (Error err = _catalog.open(*data))
            return err;
        if (Error err = _sys.init3D(swbf::kShellWidth, swbf::kShellHeight, _renderer))
            return err;
        _mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, !audio::startMixerOutput(_sys, _mixer)};
        _sys.setMouseCursorVisible(false);
        _sys.setTextInput(true);
        Error err = openMenus(swbf::ShellState(*data, _target.savePath));
        uint64_t last = _sys.getMillis();
        while (!err && !_shell->isLeaving() && handleEvents()) {
            const uint64_t now = _sys.getMillis();
            update(std::min(float(now - last) / 1000, kLongestFrame));
            last = now;
            err = draw();
            if (!err)
                err = goOn();
            _sys.delayMillis(1);
        }
        _battle.reset();
        _loading.reset();
        _shell.reset();
        return err;
    }

private:
    // False once the window's closed.
    bool handleEvents() {
        Event event;
        while (_sys.pollEvent(event)) {
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                return false;
            if (_battle)
                _battle->handle(event);
            else if (!_loading)
                _shell->handle(event);
        }
        return true;
    }

    void update(float seconds) {
        if (_battle) {
            _battle->update(seconds);
        } else if (_loading) {
            _loading->update(seconds);
            _shell->sounds().update(seconds);
        } else {
            _shell->update(seconds);
        }
        if (const bool turns = _battle && _battle->turnsByMouse(); turns != _turning) {
            _turning = turns;
            _sys.setRelativeMouse(turns);
        }
    }

    Error draw() {
        if (_battle)
            return _battle->draw();
        return _loading ? _loading->draw() : _shell->draw();
    }

    // From the menus to the loading screen, the battle, and the next one or the menus.
    Error goOn() {
        if (_battle) {
            if (!_battle->isLeaving() || _shell->isLeaving())
                return Error::success();
            const bool decided = _battle->isDecided();
            const bool won = _battle->isWon();
            _battle.reset();
            _missions.pop_front();
            if (decided && !_missions.empty()) {
                startLoading();
                return Error::success();
            }
            swbf::ShellState state = _shell->leave();
            state.battleKnown = decided;
            state.battleWon = won;
            return openMenus(std::move(state));
        }
        if (_loading) {
            if (!_loading->isOver())
                return Error::success();
            _loading.reset();
            return startBattle();
        }
        if (_shell->isEntering()) {
            _missions.assign(_shell->missions().begin(), _shell->missions().end());
            startLoading();
        }
        return Error::success();
    }

    Error openMenus(swbf::ShellState state) {
        _shell.reset();
        _shell = std::make_unique<swbf::Shell>(*_renderer, _mixer, _catalog, std::move(state));
        return _shell->start();
    }

    void startLoading() {
        _loading = std::make_unique<swbf::LoadingScreen>(
            *_renderer, _shell->sounds(), _catalog, _missions.front().map.substr(0, kMapName),
            [this](const std::string &key) { return _shell->localize(key); });
    }

    Error startBattle() {
        swbf::ShellState state = _shell->leave();
        _shell.reset();
        _shell =
            std::make_unique<swbf::Shell>(*_renderer, _mixer, _catalog, std::move(state), swbf::Shell::Place::kBattle);
        if (Error err = _shell->start())
            return err;
        _battle = std::make_unique<swbf::BattleGame>(*_renderer, _catalog, *_shell, _missions.front(),
                                                     uint32_t(_sys.getMillis()));
        const Error err = _battle->start();
        if (!err)
            return err;
        // The menus say why.
        _battle.reset();
        state = _shell->leave();
        state.error = swbf::kNoticeError;
        state.errorText = swbf::toUtf16(err.message);
        return openMenus(std::move(state));
    }

    System &_sys;
    GameTarget _target;
    audio::Mixer _mixer;
    Catalog _catalog;
    gfx::Renderer3D *_renderer = nullptr;
    std::unique_ptr<swbf::Shell> _shell; // the menus', or a battle's
    std::unique_ptr<swbf::LoadingScreen> _loading;
    std::unique_ptr<swbf::BattleGame> _battle;
    std::deque<swbf::Mission> _missions; // the one played first, and those after it
    bool _turning = false;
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
        caps.resumeRestriction =
            std::string(swbf::kName) + " saves no battles, and a saved Galactic Conquest is loaded from its own menus.";
        caps.pauseRestriction = "Escape pauses a battle; Reluva's own pause hasn't been tested with it.";
        caps.fpsRestriction = "A shared frame cap hasn't been tested with it.";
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
