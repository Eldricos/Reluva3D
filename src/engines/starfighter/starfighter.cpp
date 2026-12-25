// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Wars: Starfighter: the engine's MetaEngine (its name, the releases it
// recognises, importing the game) and its Engine, which plays the game's own
// program in the x86 emulator (docs/engines/starfighter/systems/running.md).

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/starfighter/detection.h"
#include "engines/starfighter/host/player.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva::starfighter {

namespace {

// Reluva's settings for the game (MetaEngine::engineOptions).
constexpr const char *kResolution = "resolution";
constexpr const char *kDrawing = "drawing";
constexpr const char *kJoystick = "joystick";

DisplaySize displaySize(const std::map<std::string, std::string> &settings) {
    const auto it = settings.find(kResolution);
    DisplaySize chosen;
    if (it != settings.end() && it->second == "800x600")
        chosen = {800, 600};
    else if (it != settings.end() && it->second == "1024x768")
        chosen = {1024, 768};
    return chosen;
}

/**
 * The game running: its program played (Player), its frames shown, the
 * player's input passed on, until it ends or the player leaves.
 */
class StarfighterEngine : public Engine {
public:
    StarfighterEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (detectGame("", _target.path).empty())
            return Error::fail("Star Wars: Starfighter's files aren't in " + _target.path.string());
        // Without an audio device nothing is heard; the game still plays.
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
        return play(audioStop.on ? &mixer : nullptr);
    }

private:
    Error play(audio::Mixer *mixer) {
        const DisplaySize display = displaySize(_target.settings);
        Player player(_target.path, _target.savePath, display, mixer);
        const auto drawing = _target.settings.find(kDrawing);
        player.setGpu(drawing == _target.settings.end() || drawing->second != "processor");
        const auto joystick = _target.settings.find(kJoystick);
        const bool offerPad = joystick == _target.settings.end() || joystick->second != "off";
        const auto passPad = [&] {
            GamepadState pad;
            if (offerPad)
                player.gamepad(_sys.readGamepad(pad) ? &pad : nullptr);
        };
        passPad();
        player.controls(_target.settings);
        player.start();
        // Pausing stops the program and its clock, on their own thread, not
        // only the frames shown.
        struct WindowPolicy {
            System &sys;
            Player &player;
            ~WindowPolicy() {
                sys.setPauseHandshake({});
                player.pause(false);
                sys.setRelativeMouse(false);
            }
        } windowPolicy{_sys, player};
        _sys.setPauseHandshake([&player](bool suspend) { return player.pause(suspend); });
        resize(display.width, display.height);
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.updateScreen(_screen); // black while it loads
        bool mouseHeld = false;
        while (true) {
            if (player.mouseHeld() != mouseHeld) {
                mouseHeld = !mouseHeld;
                _sys.setRelativeMouse(mouseHeld);
            }
            Event event;
            while (_sys.pollEvent(event)) {
                const bool toLauncher = event.type == EventType::kReturnToLauncher;
                if (!toLauncher && event.type != EventType::kQuit)
                    player.input(event);
                else if (confirmQuit(toLauncher))
                    return Error::success();
            }
            passPad();
            show(player);
            if (const std::string said = player.takeOutput(); !said.empty())
                std::fputs(said.c_str(), stderr);
            std::string error;
            if (player.finished(error))
                return error.empty() ? Error::success()
                                     : Error::fail("The game stopped, and what it hadn't saved is lost: " + error);
            _sys.delayMillis(2);
        }
    }

    void resize(int width, int height) {
        _sys.initGraphics(width, height, PixelFormat::kRGBA32);
        _screen.create(width, height, PixelFormat::kRGBA32);
    }

    void show(Player &player) {
        int width = 0;
        int height = 0;
        if (!player.frame(_pixels, width, height))
            return;
        if (width != _screen.w || height != _screen.h)
            resize(width, height);
        // 0xAARRGGBB to R, G, B, A in memory.
        for (int y = 0; y < height; ++y) {
            uint8_t *row = _screen.row(y);
            for (int x = 0; x < width; ++x, row += 4) {
                const uint32_t v = _pixels[size_t(y) * size_t(width) + size_t(x)];
                row[0] = uint8_t(v >> 16);
                row[1] = uint8_t(v >> 8);
                row[2] = uint8_t(v);
                row[3] = 255;
            }
        }
        _sys.updateScreen(_screen);
    }

    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. What the game hasn't saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::vector<uint32_t> _pixels;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing the game, and making a StarfighterEngine.
 */
class StarfighterMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "starfighter"; }
    const char *name() const override { return "Star Wars: Starfighter"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {"Game/Europa.exe", "Starfighter.exe"};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? verifyGame(dir) : MetaEngine::verifyGameFiles(gameId, dir);
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const std::vector<DetectedGame> found = detect(dir);
        const bool known = !found.empty() && !found[0].language.empty();
        return {"Star Wars: Starfighter", "", known ? "1.0" : "", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        // Each is there as a Word or RTF file too, for the CD's own viewer.
        return {{"Install/readme.txt", "Readme", ""},
                {"Install/trouble.rtf", "Troubleshooting Guide", ""},
                {"Install/license.txt", "License", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.actionBindings = true;
        caps.manualPause = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resumeRestriction = "The game loads its own saved games, from its menu.";
        caps.fpsRestriction = "Whether the game plays the same at every frame rate isn't known yet; it's shown at 60 "
                              "a second at most.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? Controls::actions() : std::vector<InputAction>{};
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption resolution;
        resolution.key = kResolution;
        resolution.label = "Resolution";
        resolution.tooltip = "The size the game draws at. Larger ones need a graphics card, or a fast processor.";
        resolution.choices = {{"640x480", "640x480"}, {"800x600", "800x600"}, {"1024x768", "1024x768"}};
        GameOption drawing;
        drawing.key = kDrawing;
        drawing.label = "3D Drawn By";
        drawing.tooltip = "Who draws the game's 3D: the GPU, or the processor, by the same rules (the same pictures "
                          "but for a little rounding). Without a GPU, the processor draws it.";
        drawing.choices = {{"gpu", "The GPU"}, {"processor", "The Processor"}};
        GameOption joystick;
        joystick.key = kJoystick;
        joystick.label = "Game Controller";
        joystick.tooltip = "Whether the game has the controller, whose sticks steer it only if it's connected as the "
                           "game starts.";
        joystick.choices = {{"on", "Given to the Game"}, {"off", "Left Out"}};
        return {resolution, drawing, joystick};
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return starfighter::planImport(id(), source);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StarfighterEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::starfighter

namespace reluva {

const MetaEngine &starfighterMetaEngine() {
    static const starfighter::StarfighterMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
