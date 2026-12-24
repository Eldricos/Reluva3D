// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Starfleet Academy: the engine's MetaEngine (its name,
// recognising and importing the game, making an Engine to run it) and its
// Engine, which runs the game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/config.h"
#include "common/native_binding_sync.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/stacademy/detection.h"
#include "engines/stacademy/game/controls.h"
#include "engines/stacademy/game/saves.h"
#include "engines/stacademy/host/command_keys.h"
#include "engines/stacademy/host/game_process.h"
#include "engines/stacademy/host/player.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace reluva::stacademy {

namespace {

// The size of its pictures.
constexpr int kWidth = 640;
constexpr int kHeight = 480;

// The setting for which of the game's two programs is played.
constexpr const char *kDrawing = "drawing";
constexpr const char *kDirect3D = "direct3d";
// Whether the game has the machine's network, and the machines its
// broadcasts go to in place of the local network's.
constexpr const char *kNetwork = "network";
constexpr const char *kNetworkOff = "off";
constexpr const char *kBroadcast = "broadcast";

// The rates its missions were seen to go the same at
// (docs/engines/stacademy/systems/running.md), and the one it plays at
// unless a limit is set: it has none of its own.
constexpr int kSlowestFps = 30;
constexpr int kFastestFps = 100;
constexpr int kUsualFps = 60;

/**
 * The game running: its program played (Player), its picture shown and
 * the player's input passed on, until it exits or the player leaves.
 */
class StacademyEngine : public Engine {
public:
    StacademyEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // Without an audio device nothing is heard; the game still plays.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        if (Error err = resize(kWidth, kHeight))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        // It draws its own pointer, moved by how far the mouse moves.
        struct MouseBack {
            System &sys;
            ~MouseBack() {
                sys.setRelativeMouse(false);
                sys.setMouseCursorVisible(true);
            }
        } mouseBack{_sys};
        _sys.setMouseCursorVisible(false);
        _sys.setRelativeMouse(true);
        return play(audioOut ? &mixer : nullptr);
    }

private:
    // Two-way synchronization of the game's own keys with the launcher's
    // bindings, opted into per game: as play starts, then once it's over.
    // Entering, those both sides then agree on leave `settings`: they're
    // the game's.
    void synchronizeKeys(bool entering, bool &blocked, std::map<std::string, std::string> &settings) const {
        if (blocked || !_target.bindingConfig || _target.savePath.empty() ||
            _target.bindingConfig->get(_target.target, "native_binding_sync") != "1")
            return;
        const auto actions = bridgeActions();
        Config &config = *_target.bindingConfig;
        KeyFileAdapter native(_target.path, _target.savePath);
        if (!input::synchronizeNativeBindings(config, _target.target, actions, native, entering, blocked) || !entering)
            return;
        settings = config.settingsFor(_target.target);
        std::set<std::string> invalid;
        input::ConfigBindingAdapter launcher(config, _target.target, actions);
        input::useAcknowledgedNativeBindings(settings, launcher.readBaseline(invalid), native.readBindings());
    }

    Error play(audio::Mixer *mixer) {
        auto settings = _target.settings;
        bool blocked = false;
        synchronizeKeys(true, blocked, settings);
        const Error err = playGame(mixer, settings);
        if (!err)
            synchronizeKeys(false, blocked, settings);
        return err;
    }

    Error playGame(audio::Mixer *mixer, const std::map<std::string, std::string> &settings) {
        CommandKeys keys(settings);
        Player player(_target.path, _target.savePath, mixer);
        if (const auto drawing = _target.settings.find(kDrawing);
            drawing != _target.settings.end() && drawing->second == kDirect3D)
            player.setProgram(kDirect3DProgram);
        player.setTakenCommands(keys.taken());
        const int limit = settings::display(_target.settings).fpsLimit;
        player.setFrameRate(limit ? std::clamp(limit, kSlowestFps, kFastestFps) : kUsualFps);
        if (!_target.resumeSave.empty()) {
            const auto saves = savedMissions(_target.savePath);
            const auto save = std::find_if(saves.begin(), saves.end(), [this](const SavedMission &s) {
                return std::to_string(s.slot) == _target.resumeSave;
            });
            if (save == saves.end())
                return Error::fail("The saved game to continue isn't there any more, or can't be read.");
            player.setResumeSlot(save->slot);
        }
        if (const auto network = _target.settings.find(kNetwork);
            network == _target.settings.end() || network->second != kNetworkOff) {
            x86::Winsock::Options options;
            options.sockets = _sys.sockets();
            const auto machines = _target.settings.find(kBroadcast);
            if (options.sockets && machines != _target.settings.end())
                options.broadcastTo = x86::machineAddresses(*options.sockets, machines->second);
            player.setNetwork(std::move(options));
        }
        passPads(player, keys);
        player.start();
        // The launcher's pause holds the program too, its clock and films
        // with it. Cleared before the player goes.
        _sys.setPauseHandshake([&player, &keys](bool suspend) {
            if (suspend) {
                if (player.networked())
                    return false;
                keys.clear();
                return player.suspend(std::chrono::milliseconds(500));
            }
            player.resume();
            return true;
        });
        struct HandshakeClear {
            System &sys;
            ~HandshakeClear() { sys.setPauseHandshake({}); }
        } handshakeClear{_sys};
        Picture picture;
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                } else if (!keys.event(ev, player)) {
                    player.input(ev);
                }
            }
            passPads(player, keys);
            keys.update(player);
            if (player.frame(picture)) {
                if (picture.width != _screen.w || picture.height != _screen.h)
                    if (Error err = resize(picture.width, picture.height))
                        return err;
                show(picture);
            }
            bool ended = false;
            std::string error;
            if (player.finished(ended, error)) {
                if (error.empty())
                    return Error::success();
                return Error::fail(ended ? error
                                         : "The game went where Reluva can't follow it yet, and stopped: " + error);
            }
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

    Error resize(int width, int height) {
        if (Error err = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
            return err;
        _screen.create(width, height, PixelFormat::kRGBA32);
        _sys.updateScreen(_screen); // black while it loads
        return Error::success();
    }

    void show(const Picture &picture) {
        const uint32_t *from = picture.pixels.data();
        for (int y = 0; y < picture.height; ++y) {
            uint8_t *row = _screen.row(y);
            for (int x = 0; x < picture.width; ++x, ++from, row += 4) {
                row[0] = uint8_t(*from >> 16);
                row[1] = uint8_t(*from >> 8);
                row[2] = uint8_t(*from);
                row[3] = 255;
            }
        }
        _sys.updateScreen(_screen);
    }

    // The controllers, as the program's joysticks. It leaves them alone
    // until its own Settings are told to use one.
    void passPads(Player &player, CommandKeys &keys) {
        for (int i = 0; i < x86::Joysticks::kConnectable; ++i) {
            GamepadState pad;
            GamepadState *connected = _sys.readGamepad(i, pad) ? &pad : nullptr;
            keys.controller(i, connected, player);
            player.gamepad(i, connected);
        }
    }

    // Whether to leave after the window was closed (or, `toLauncher`, the
    // launcher was asked for): what the game hasn't saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. What the game hasn't saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
};

/** The engine as the launcher sees it. */
class StacademyMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stacademy"; }
    const char *name() const override { return "Star Trek: Starfleet Academy"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return stacademy::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return stacademy::addToImport(plan, source, message);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? stacademy::missingParts(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return stacademy::verifyGameFiles(dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {name(), "", isKnownRelease(dir) ? "1.00" : "", ""};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"sfa.exe", "sfad3d.exe"} : std::vector<std::string>{};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"readme.txt", "Readme", ""}, {"netproft.txt", "Net Profit Guide", ""}};
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption drawing;
        drawing.key = kDrawing;
        drawing.label = "3D Drawing";
        drawing.tooltip = "Which of the game's two programs is played: the one that draws its 3D itself, in 256 "
                          "colours, or the one that draws it with Direct3D, shaded more smoothly. Saved games "
                          "are shared.";
        drawing.choices = {{"software", "The Game's Own"}, {kDirect3D, "Direct3D"}};
        GameOption network;
        network.key = kNetwork;
        network.label = "Network Play";
        network.tooltip = "The game's IPX network play, over the machine's network: the others play on Reluva too, "
                          "on the same local network. A network game can't be paused.";
        network.choices = {{"on", "On"}, {kNetworkOff, "Off"}};
        GameOption machines;
        machines.key = kBroadcast;
        machines.label = "Other Players' Addresses";
        machines.tooltip = "Only for playing beyond the local network: the other players' addresses, with commas "
                           "between, each player giving all of the others'. Empty, the local network is searched.";
        machines.text = true;
        return {drawing, network, machines};
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kSynced;
        caps.manualPause = true;
        caps.resume = true;
        caps.minimumSafeFps = kSlowestFps;
        caps.maximumSafeFps = kFastestFps;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? bridgeActions() : std::vector<InputAction>{};
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        std::vector<SavedGameInfo> saves;
        for (const SavedMission &save : savedMissions(target.savePath)) {
            std::error_code ec;
            const auto modified = std::filesystem::last_write_time(save.file, ec);
            const int64_t seconds = ec ? 0
                                       : std::chrono::duration_cast<std::chrono::seconds>(
                                             (modified - std::filesystem::file_time_type::clock::now()) +
                                             std::chrono::system_clock::now().time_since_epoch())
                                             .count();
            saves.push_back({std::to_string(save.slot), save.name, seconds});
        }
        return saves;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StacademyEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::stacademy

namespace reluva {

const MetaEngine &stacademyMetaEngine() {
    static const stacademy::StacademyMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
