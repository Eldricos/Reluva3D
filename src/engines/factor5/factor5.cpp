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
#include "engines/factor5/picture.h"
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
                sys.setGamepadForce({});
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
        Picture picture(_sys, _target.settings);
        if (Error e = picture.open())
            return e;
        player.keepScenes(picture.onCard());
        player.setWidescreen(picture.wideWidth());
        Error e = play(player, picture);
        // Before the player goes: the handshake calls it.
        _sys.setPauseHandshake({});
        return e;
    }

private:
    Error play(Player &player, Picture &picture) {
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
                picture.toGame(ev);
                player.input(ev);
            }
            GamepadState pad;
            if (!focused || !_sys.readGamepad(0, pad))
                pad = {};
            player.controller(pad);
            passForce(pad.forceFeedback ? player.force() : GamepadForce{});
            if (Error e = show(player, picture))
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

    // Gives the controller the game's force: at once when it changes, and
    // now and then while it lasts, since the window drops it when it's paused
    // or the controller is changed.
    void passForce(const GamepadForce &force) {
        constexpr uint64_t kAgainMs = 250;
        const uint64_t now = _sys.getMillis();
        if (force == _force && (force == GamepadForce{} || now - _forceSentMs < kAgainMs))
            return;
        _sys.setGamepadForce(force);
        _force = force;
        _forceSentMs = now;
    }

    Error show(Player &player, Picture &picture) {
        int width = 0;
        int height = 0;
        std::shared_ptr<const x86::DirectX::Scene> scene;
        if (!player.frame(_pixels, width, height, scene) || width <= 0 || height <= 0)
            return Error::success();
        return picture.show(_pixels, width, height, scene.get());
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
    std::vector<uint32_t> _pixels;
    GamepadForce _force; // the controller's, as last given
    uint64_t _forceSentMs = 0;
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

    // The first choice of each is the default.
    std::vector<GameOption> engineOptions() const override {
        GameOption drawing;
        drawing.key = "drawing";
        drawing.label = "3D Drawing";
        drawing.tooltip = "The game's Direct3D drawn in software, one pixel for each of its own; or on the graphics "
                          "card, which can draw it larger and smoother.";
        drawing.choices = {{"software", "In Software"}, {"gpu", "On the Graphics Card"}};
        GameOption size;
        size.key = "renderscale";
        size.label = "Picture Size";
        size.tooltip = "With the 3D on the graphics card, the game's 640x480 (wider in widescreen) drawn at this many "
                       "times its size: the same picture with finer 3D. The text and gauges are enlarged as they are.";
        size.choices = {
            {"2", "2x (1280x960)"}, {"1", "1x (640x480)"}, {"3", "3x (1920x1440)"}, {"4", "4x (2560x1920)"}};
        GameOption smoothing;
        smoothing.key = "antialiasing";
        smoothing.label = "Anti-aliasing";
        smoothing.tooltip = "With the 3D on the graphics card, the edges of its polygons smoothed by multisampling, as "
                            "far as the card can.";
        smoothing.choices = {{"4", "4x"}, {"2", "2x"}, {"off", "Off"}};
        GameOption widescreen;
        widescreen.key = "widescreen";
        widescreen.label = "Widescreen";
        widescreen.tooltip =
            "Flight on a wider screen, seeing more at the sides, as tall as it is at 4:3, its gauges at "
            "the edges. The menus between missions stay 4:3 in the middle.";
        widescreen.choices = {{"off", "Off (4:3)"}, {"16:9", "16:9"}, {"16:10", "16:10"}, {"21:9", "21:9"}};
        GameOption rate;
        rate.key = "framerate";
        rate.label = "Frame Rate";
        rate.tooltip = "How many frames a second flight is shown at, at most; the menus keep to 60. A display slower "
                       "than the rate shows no more than its own.";
        rate.choices = {{"60", "60"}, {"30", "30"}, {"120", "120"}, {"144", "144"}};
        GameOption forces;
        forces.key = "forcefeedback";
        forces.label = "Force Feedback";
        forces.tooltip = "The game's force feedback, as a pad's rumble or a wheel's motor. It's for pilots who have "
                         "it on in the game's own Controls menu, as new ones do.";
        forces.choices = {{"on", "On"}, {"off", "Off"}};
        return {drawing, size, smoothing, widescreen, rate, forces};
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
        caps.fpsRestriction =
            "The engine's own Frame Rate setting paces flight, and keeps the menus, which haven't been "
            "checked at other rates, to 60 frames a second.";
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
