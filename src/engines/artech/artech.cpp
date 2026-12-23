// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech: the engine's MetaEngine (its name, recognising and importing its
// games, making an Engine to run one) and its Engine, which plays Wheel of
// Fortune 2003 by running its own program
// (docs/engines/artech/games/wof2003/systems/hosting.md).

#include "audio/mixer.h"
#include "common/settings.h"
#include "common/verify.h"
#include "engines/artech/detection.h"
#include "engines/artech/host/controls.h"
#include "engines/artech/host/player.h"
#include "engines/engine.h"

#include <array>
#include <map>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::artech {

namespace {

/**
 * The game played: its program on a thread of its own (Player), its frames
 * shown, the window's input passed on and its sound on the mixer, until it
 * ends or the player leaves.
 */
class ArtechEngine : public Engine {
public:
    ArtechEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        // Without an audio device nothing plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, _audioOut};
        return play();
    }

private:
    // The mouse is held by the window: the game reads the mouse's movement
    // and draws its own pointer.
    Error play() {
        Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr);
        Controls controls(_target.settings, [&player](const Event &ev) { player.input(ev); });
        player.start();
        // The launcher's pause holds the program too: its threads would
        // otherwise go on, the turn's clock and the game's timer with them.
        // Cleared before the player goes.
        _sys.setPauseHandshake([&player, &controls](bool suspend) {
            if (suspend) {
                controls.release();
                return player.suspend(std::chrono::milliseconds(500));
            }
            player.resume();
            return true;
        });
        struct HandshakeClear {
            System &sys;
            ~HandshakeClear() { sys.setPauseHandshake({}); }
        } handshakeClear{_sys};
        int width = kWidth;
        int height = kHeight;
        auto screen = [&] {
            _sys.initGraphics(width, height, PixelFormat::kRGBA32);
            _screen.create(width, height, PixelFormat::kRGBA32);
            _sys.setMouseCursorVisible(false);
            _sys.setRelativeMouse(true);
        };
        screen();
        _sys.updateScreen(_screen); // black while it starts
        _sys.setWindowTitle("Reluva - " + _target.description);
        std::vector<uint32_t> pixels;
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool leaving = ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher;
                if (leaving && confirmQuit(ev.type == EventType::kReturnToLauncher))
                    return Error::success();
                if (!leaving)
                    controls.event(ev);
            }
            std::array<std::optional<GamepadState>, 2> pads;
            for (int i = 0; i < 2; ++i)
                if (GamepadState pad; _sys.readGamepad(i, pad))
                    pads[size_t(i)] = pad;
            controls.update(_sys.getMillis(), pads);
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h)) {
                if (w != width || h != height) {
                    width = w, height = h;
                    screen();
                }
                // 0xAARRGGBB to R, G, B, A in memory.
                for (int y = 0; y < height; ++y) {
                    uint8_t *row = _screen.row(y);
                    for (int x = 0; x < width; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(width) + size_t(x)];
                        row[0] = uint8_t(v >> 16), row[1] = uint8_t(v >> 8), row[2] = uint8_t(v), row[3] = 255;
                    }
                }
                _sys.updateScreen(_screen);
            }
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            _sys.delayMillis(5);
        }
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): the player is asked, as a game being played
    // would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. A game being played will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    // The game's screen, until it sets its own.
    static constexpr int kWidth = 800;
    static constexpr int kHeight = 600;
    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a ArtechEngine to run one.
 */
class ArtechMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "artech"; }
    const char *name() const override { return "Artech"; }

    // Made for Artech's family of games, though Reluva has only this one
    // (docs/engines/artech/README.md).
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(id(), dir); }

    // An install and an import both have it at the top.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kWof2003 ? std::vector<std::string>{"Wheel3.exe"} : std::vector<std::string>{};
    }

    // One release, the English one, known; no patch or expansion.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != kWof2003)
            return {};
        return {"Wheel of Fortune 2003", "", "", ""};
    }

    // An install has no movies, and without them a game can't be finished
    // (game-files.md).
    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kWof2003 ? artech::missingParts(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kWof2003)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kWof2003)
            return caps;
        caps.actionBindings = true;
        // Controls takes SDL's joystick events as they come, and polls the pads.
        caps.joystickEventMode = JoystickEventMode::kRaw;
        // Its Options are the turn's time and the sound: no controls menu.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "The game has no saved games: wheel.ini keeps only its players' records, and a game "
                                 "left before its end is lost.";
        caps.pauseRestriction = "Pause/Break hasn't been checked with the game yet; Escape opens the game's own "
                                "PAUSED screen during a turn.";
        caps.fpsRestriction = "The game's own program paces itself, on a timer every 16 ms; a shared frame cap "
                              "hasn't been tested with it.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kWof2003 ? controlActions() : std::vector<InputAction>{};
    }

    // The setup's Help Files, at the top of an install and an import
    // (game-files.md); the game opens neither.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kWof2003)
            return {};
        return {{"ReadMe.txt", "Read Me", ""}, {"License.txt", "License Agreement", ""}};
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return artech::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return artech::addToImport(id(), plan, source, message);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ArtechEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::artech

namespace reluva {

const MetaEngine &artechMetaEngine() {
    static const artech::ArtechMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
