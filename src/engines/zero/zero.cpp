// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine.

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/zero/swbf/detection.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/game.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace reluva::zero {

namespace {

// The longest a frame may take what's shown on by: after a pause it goes on
// from where it was.
constexpr float kLongestFrame = 0.1f;
constexpr const char *kMeetingServer = "meeting_server"; // the option's key

/** The game running, on a system's screen and with its events. */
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
        _sys.setMouseConfinementAllowed(false); // in the menus
        struct Permissions {
            System &sys;
            ~Permissions() {
                sys.setMouseConfinementAllowed(true);
                sys.setFocusPauseAllowed(true);
            }
        } permissions{_sys};
        _sys.setTextInput(true);
        const auto meetingServer = _target.settings.find(kMeetingServer);
        swbf::Network network(swbf::Network::machineOf(_sys),
                              meetingServer == _target.settings.end() ? std::string() : meetingServer->second,
                              swbf::fingerprintOf(_catalog));
        swbf::Game game(*_renderer, _mixer, _catalog, uint32_t(_sys.getMillis()), &network);
        game.setBindings(_target.settings);
        Error err = game.start(swbf::ShellState(*data, _target.savePath));
        uint64_t last = _sys.getMillis();
        while (!err && !game.isLeaving() && handleEvents(game)) {
            const uint64_t now = _sys.getMillis();
            const float seconds = std::min(float(now - last) / 1000, kLongestFrame);
            GamepadState pad;
            game.take(_sys.readGamepad(pad) ? &pad : nullptr, seconds);
            game.update(seconds);
            last = now;
            // The others in a session don't wait.
            _sys.setFocusPauseAllowed(!game.isTogether());
            if (const bool turns = game.turnsByMouse(); turns != _turning) {
                _turning = turns;
                _sys.setRelativeMouse(turns);
                _sys.setMouseConfinementAllowed(turns);
            }
            err = game.draw();
            if (!err)
                err = game.goOn();
            _sys.delayMillis(1);
        }
        return err;
    }

private:
    // False once the window's closed.
    bool handleEvents(swbf::Game &game) {
        Event event;
        while (_sys.pollEvent(event)) {
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                return false;
            game.handle(event);
        }
        return true;
    }

    System &_sys;
    GameTarget _target;
    audio::Mixer _mixer;
    Catalog _catalog;
    gfx::Renderer3D *_renderer = nullptr;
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

    std::vector<GameOption> engineOptions() const override {
        GameOption server;
        server.key = kMeetingServer;
        server.label = "Meeting Server";
        server.tooltip = "Where games on the Internet are listed, for playing with others: a host name, or an "
                         "address. Anyone can run one, with reluva-tool meet-server. Without one, games are "
                         "joined by their IP address, or found on the local network.";
        server.text = true;
        return {server};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != swbf::kGameId)
            return caps;
        caps.actionBindings = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.nativeControls = NativeControls::kLimited;
        caps.nativeControlsNotice =
            "The game's Options hold keys for each player it knows, which Reluva can't tell apart before they've "
            "been chosen. They still work for every control that isn't set here.";
        caps.resumeRestriction =
            std::string(swbf::kName) + " saves no battles, and a saved Galactic Conquest is loaded from its own menus.";
        caps.manualPause = true;
        caps.pauseRestriction = "Available except in Multiplayer sessions, where the others don't wait.";
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 240;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == swbf::kGameId ? swbf::inputActions() : std::vector<InputAction>{};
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
