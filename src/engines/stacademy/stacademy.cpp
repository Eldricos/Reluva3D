// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Starfleet Academy: the engine's MetaEngine (its name,
// recognising and importing the game, making an Engine to run it) and its
// Engine, which runs the game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/stacademy/detection.h"
#include "engines/stacademy/host/game_process.h"
#include "engines/stacademy/host/player.h"

#include <chrono>
#include <memory>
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
    Error play(audio::Mixer *mixer) {
        Player player(_target.path, _target.savePath, mixer);
        if (const auto drawing = _target.settings.find(kDrawing);
            drawing != _target.settings.end() && drawing->second == kDirect3D)
            player.setProgram(kDirect3DProgram);
        passPads(player);
        player.start();
        // The launcher's pause holds the program too, its clock and films
        // with it. Cleared before the player goes.
        _sys.setPauseHandshake([&player](bool suspend) {
            if (suspend)
                return player.suspend(std::chrono::milliseconds(500));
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
                if (ev.type != EventType::kQuit && ev.type != EventType::kReturnToLauncher)
                    player.input(ev);
                else if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                    return Error::success();
            }
            passPads(player);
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
    void passPads(Player &player) {
        for (int i = 0; i < x86::Joysticks::kConnectable; ++i) {
            GamepadState pad;
            player.gamepad(i, _sys.readGamepad(i, pad) ? &pad : nullptr);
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
        return {drawing};
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.nativeControls = NativeControls::kLimited;
        caps.nativeControlsNotice = "Its keys are set in the game, on its Settings menu's Keyboard page, and a "
                                    "controller is turned on and calibrated on its Controls page.";
        caps.manualPause = true;
        caps.resumeRestriction = "Reluva runs the game's own program; load saved games from its own menu.";
        caps.fpsRestriction = "The game draws as fast as it can, held to 60 frames a second; other limits haven't "
                              "been tested with it.";
        return caps;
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
