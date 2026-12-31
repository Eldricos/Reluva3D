// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Factor 5: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which plays
// the retail program in the x86 emulator (host/player.h).

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/host/flight_controls.h"
#include "engines/factor5/host/player.h"
#include "engines/factor5/import.h"
#include "engines/factor5/verify.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::factor5 {

namespace {

constexpr const char *kNoCd = "Rogue Squadron 3D checks for its CD as it starts and reads its menus' pictures from "
                              "it, and the CD's files aren't in this folder or beside it.";

/**
 * The game running: its program on a thread of its own (Player), its frames
 * shown in the window and the player's input passed on, until it ends or
 * the player leaves.
 */
class Factor5Engine : public Engine {
public:
    Factor5Engine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const std::filesystem::path cdData = findCdData(_target.path, _target.settings);
        if (cdData.empty())
            return Error::fail(kNoCd);
        // The window's part in play, given back for the launcher after it.
        struct WindowPolicy {
            System &sys;
            ~WindowPolicy() {
                sys.setPauseHandshake({});
                sys.setRelativeMouse(false);
                sys.setMouseCursorVisible(true);
                sys.setMouseConfinementAllowed(true);
            }
        } windowPolicy{_sys};
        // Without an audio device the game still has its sound card, unheard.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        struct AudioOutput {
            System &sys;
            bool on;
            ~AudioOutput() {
                if (on)
                    sys.stopAudio();
            }
        } audioOutput{_sys, !audio::startMixerOutput(_sys, mixer)};
        Player player(_target.path, cdData, _target.savePath, audioOutput.on ? &mixer : nullptr, _target.settings);
        _sys.setPauseHandshake([&player](bool suspend) { return player.pause(suspend); });
        _sys.setWindowTitle("Reluva - " + _target.description);
        // The game draws its own pointer, which is free to leave the window.
        _sys.setMouseCursorVisible(false);
        _sys.setMouseConfinementAllowed(false);
        if (Error e = resize(640, 480))
            return e;
        _sys.updateScreen(_screen); // black while it starts
        Error e = play(player);
        // Before the player goes: the handshake calls it.
        _sys.setPauseHandshake({});
        return e;
    }

private:
    Error play(Player &player) {
        bool steering = false; // the mouse is the ship's stick, held by the window
        bool focused = true;
        player.start();
        while (true) {
            if (const bool steers = player.mouseSteers(); steers != steering) {
                steering = steers;
                _sys.setRelativeMouse(steering);
                _sys.setMouseConfinementAllowed(steering);
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool toLauncher = ev.type == EventType::kReturnToLauncher;
                if (toLauncher || ev.type == EventType::kQuit) {
                    if (confirmQuit(toLauncher))
                        return Error::success();
                    continue;
                }
                if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained)
                    focused = ev.type == EventType::kFocusGained;
                player.input(ev);
            }
            GamepadState pad;
            if (!focused || !_sys.readGamepad(0, pad))
                pad = {};
            player.controller(pad);
            if (Error e = show(player))
                return e;
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            std::string error;
            if (player.finished(error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            // The window's events are looked at between the game's frames.
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

    Error show(Player &player) {
        int width = 0;
        int height = 0;
        if (!player.frame(_pixels, width, height) || width <= 0 || height <= 0)
            return Error::success();
        if (width != _screen.w || height != _screen.h)
            if (Error e = resize(width, height))
                return e;
        // 0xAARRGGBB to R, G, B, A in memory.
        for (int y = 0; y < height; ++y) {
            uint8_t *row = _screen.row(y);
            const uint32_t *from = &_pixels[size_t(y) * size_t(width)];
            for (int x = 0; x < width; ++x, row += 4) {
                row[0] = uint8_t(from[x] >> 16);
                row[1] = uint8_t(from[x] >> 8);
                row[2] = uint8_t(from[x]);
                row[3] = 255;
            }
        }
        _sys.updateScreen(_screen);
        return Error::success();
    }

    Error resize(int width, int height) {
        _screen.create(width, height, PixelFormat::kRGBA32);
        return _sys.initGraphics(width, height, PixelFormat::kRGBA32);
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): a mission under way would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. A mission under way will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::vector<uint32_t> _pixels;
};

/** The engine as the launcher sees it. */
class Factor5MetaEngine : public MetaEngine {
public:
    const char *id() const override { return "factor5"; }
    const char *name() const override { return "Factor 5"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kRogue)
            return {};
        return {kRogueProgram, "ROGUE.EXE"};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(dir); }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kRogue)
            return {};
        return {kRogueTitle, "", detectFromTable(id(), detectionTable(), dir).empty() ? "" : "1.3", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kRogue)
            return {};
        return {
            {"README.TXT", "Readme", ""}, {"ROGUE.DOC", "Troubleshooting Guide", ""}, {"License.txt", "License", ""}};
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks = releaseChecks(detectionTable(), fallbackTable(), gameId, dir);
        for (FileCheck &check : dataChecks(dir))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        if (gameId != kRogue || detectGames(dir).empty() || !findCdData(dir, settings).empty())
            return {};
        return kNoCd;
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return factor5::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return factor5::addToImport(plan, source, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kRogue)
            return caps;
        caps.manualPause = true;
        caps.actionBindings = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        // Each pilot has their own, and which one flies is chosen in the game.
        caps.nativeControls = NativeControls::kLimited;
        caps.nativeControlsNotice = "Its Controls menu sets each pilot's own controls. An action set here works in "
                                    "flight for every pilot, in place of theirs; the others stay as the pilot has "
                                    "them. The game's menus have their own fixed keys.";
        caps.resumeRestriction = "The game asks for a pilot in its own menus as it starts, and goes on from there.";
        caps.fpsRestriction = "The game is shown at up to 60 frames a second, as on a display of its time. It times "
                              "its flight by each frame, which hasn't been checked at other rates.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kRogue ? flightActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<Factor5Engine>(system, target);
    }
};

} // namespace

} // namespace reluva::factor5

namespace reluva {

const MetaEngine &factor5MetaEngine() {
    static const factor5::Factor5MetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
