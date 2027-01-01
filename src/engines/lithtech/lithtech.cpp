// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LithTech: the engine's MetaEngine (its name, recognising and importing
// its games, making an Engine to run one) and its Engine, which runs the
// game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/lithtech/controls.h"
#include "engines/lithtech/detection.h"
#include "engines/lithtech/formats/config_file.h"
#include "engines/lithtech/host/player.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::lithtech {

namespace {

// The game's options, as kept in reluva.ini.
constexpr const char *kUnlockCourses = "unlockcourses";
constexpr const char *kJoystick = "joystick";

bool isOn(const GameTarget &target, const char *option, bool byDefault) {
    const auto it = target.settings.find(option);
    return it == target.settings.end() ? byDefault : it->second != "0";
}

/**
 * The game running: its program played (Player), its picture shown and
 * the player's input passed on, until it exits or the player leaves.
 */
class LithtechEngine : public Engine {
public:
    LithtechEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (Error err = unlockCourses(_target.path, _target.savePath, isOn(_target, kUnlockCourses, false)))
            return err;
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
        if (Error err = resize(kFirstWidth, kFirstHeight))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        Player player(_target.path, _target.savePath, audioOut ? &mixer : nullptr);
        player.setControls(_target.settings);
        player.setJoystick(isOn(_target, kJoystick, true));
        passController(player);
        player.start();
        // The launcher's pause holds the program too. The mouse is the
        // game's while it runs: it draws a pointer of its own, moved by
        // the mouse's movement alone (running.md).
        _sys.setPauseHandshake([&player](bool suspend) {
            if (suspend)
                return player.suspend(std::chrono::milliseconds(500));
            player.resume();
            return true;
        });
        _sys.setRelativeMouse(true);
        _sys.setMouseCursorVisible(false);
        struct Restore {
            System &sys;
            ~Restore() {
                sys.setPauseHandshake({});
                sys.setRelativeMouse(false);
                sys.setMouseCursorVisible(true);
            }
        } restore{_sys};
        return play(player);
    }

private:
    // The game's own size unless its settings say another.
    static constexpr int kFirstWidth = 640;
    static constexpr int kFirstHeight = 480;

    // The game looks for a joystick only as it starts, so it's given one
    // that stands still until there's a controller.
    void passController(Player &player) {
        GamepadState pad;
        if (!_sys.readGamepad(pad))
            pad = GamepadState{};
        player.gamepad(&pad);
    }

    Error play(Player &player) {
        _sys.updateScreen(_screen); // black while it loads
        std::vector<uint32_t> pixels;
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                player.input(ev);
            }
            passController(player);
            int width = 0;
            int height = 0;
            if (player.frame(pixels, width, height)) {
                if (width != _screen.w || height != _screen.h)
                    if (Error err = resize(width, height))
                        return err;
                for (int y = 0; y < height; ++y) {
                    uint8_t *row = _screen.row(y);
                    for (int x = 0; x < width; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * size_t(width) + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = 255;
                    }
                }
                _sys.updateScreen(_screen);
            }
            std::string error;
            if (player.finished(error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

    Error resize(int width, int height) {
        if (Error err = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
            return err;
        _screen.create(width, height, PixelFormat::kRGBA32);
        return Error::success();
    }

    // Whether to leave after the window was closed (or, `toLauncher`, the
    // launcher was asked for): the round being played would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. The round being played will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a LithtechEngine to run one.
 */
class LithtechMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "lithtech"; }
    const char *name() const override { return "LithTech"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return lithtech::planImport(id(), source);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMgm2Id)
            return MetaEngine::verifyGameFiles(gameId, dir);
        const std::filesystem::path folder = gameFolder(dir);
        return verifyFiles(folder, gameFileChecks(folder));
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != kMgm2Id)
            return {};
        return {"Mini Golf Master 2", "", "", ""};
    }

    // At the top of an import, in Game in an install. icon.ico is the
    // publisher's, not the game's.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kMgm2Id)
            return {};
        return {"MiniGolf.exe", "Game/MiniGolf.exe"};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kMgm2Id)
            return {};
        return {{"instructions.htm", "Instructions", ""},
                {"assets/instructions.htm", "Instructions", ""},
                {"ReadMe.txt", "Readme", ""},
                {"Game/ReadMe.txt", "Readme", ""},
                {"Help.txt", "Troubleshooting", ""},
                {"Game/Help.txt", "Troubleshooting", ""}};
    }

    // Its picture and its sound are its own Settings' to change.
    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        if (gameId != kMgm2Id)
            return {};
        GameOption unlock;
        unlock.key = kUnlockCourses;
        unlock.label = "Unlock All Courses";
        unlock.tooltip = "Every cup and course open from the start, and shown as finished, by a switch of the game's "
                         "own. Turned off again, the courses are as they were earned.";
        unlock.defaultOn = false;
        GameOption joystick;
        joystick.key = kJoystick;
        joystick.label = "Game Controller";
        joystick.tooltip = "A connected controller offered to the game as its joystick: the left stick turns the aim, "
                           "and pulled back changes the view. Turned off, the controller does only what's chosen for "
                           "it in Game Controls.";
        return {unlock, joystick};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kMgm2Id)
            return caps;
        // Its Settings has no list of keys to change: they're lines of
        // its default.cfg (running.md).
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.resumeRestriction = "The game doesn't save a round being played. The courses finished are kept, and "
                                 "chosen from its own menu.";
        caps.pauseRestriction = "Leaving the window pauses the game, its program held where it is; Pause/Break "
                                "hasn't been tried with it yet.";
        caps.fpsRestriction = "The game's own program draws a picture for each of the display's, 60 a second; a "
                              "shared frame cap hasn't been tested with it.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kMgm2Id ? controlActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<LithtechEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::lithtech

namespace reluva {

const MetaEngine &lithtechMetaEngine() {
    static const lithtech::LithtechMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
