// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// X-Wing: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which plays
// the retail program in the x86 emulator (host/player.h).

#include "audio/mixer.h"
#include "common/settings.h"
#include "common/verify.h"
#include "emulation/x86/directx/scene_gpu.h"
#include "engines/engine.h"
#include "engines/xwing/detection.h"
#include "engines/xwing/host/flight_controls.h"
#include "engines/xwing/host/flight_stick.h"
#include "engines/xwing/host/game_process.h"
#include "engines/xwing/host/player.h"
#include "engines/xwing/import.h"
#include "engines/xwing/verify.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva::xwing {

namespace {

constexpr const char *kOpeningMovies = "openingmovies";
constexpr const char *kSkipIntro = "skipintro"; // the program's own argument for leaving them out
constexpr const char *kDrawing = "drawing";
constexpr const char *kRenderScale = "renderscale";
constexpr const char *kAntialiasing = "antialiasing";
constexpr const char *kWidescreen = "widescreen";

/**
 * The game running: its program on a thread of its own (Player), its frames
 * shown in the window and the player's input passed on, until it ends or
 * the player leaves.
 */
class XwingEngine : public Engine {
public:
    XwingEngine(System &system, const GameTarget &target)
        : _sys(system), _target(target), _stick(mouseFlight(setting("mousestick"))) {
        _controls.configure(target.settings);
    }

    Error run() override {
        const auto cds = findCds(_target.path, _target.settings);
        if (std::string missing = missingDiscs(cds); !missing.empty())
            return Error::fail(std::move(missing));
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
        struct ForcesEnd {
            System &sys;
            ~ForcesEnd() { sys.setGamepadForce({}); }
        } forcesEnd{_sys};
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
        Player player(_target.path, cds, _target.savePath, audioOutput.on ? &mixer : nullptr, commandLine());
        _sys.setPauseHandshake([this, &player](bool suspend) {
            if (!player.pause(suspend))
                return false;
            if (suspend)
                push({});
            return true;
        });
        _sys.setWindowTitle("Reluva - " + _target.description);
        // The game draws its own pointer, which is free to leave the window.
        _sys.setMouseCursorVisible(false);
        _sys.setMouseConfinementAllowed(false);
        // Asked for once: the game can't change how it's drawn as it goes.
        _gpu = setting(kDrawing) == "gpu";
        _scenes.useCorners(); // its text and gauges are Direct3D's too
        resize(640, 480);
        struct RendererGone {
            x86::SceneGpu &scenes;
            ~RendererGone() { scenes.setRenderer(nullptr); }
        } rendererGone{_scenes};
        player.keepScenes(_gpu);
        player.setNetwork(x86::DirectPlay::networkOf(_sys));
        int across = 0;
        int down = 0;
        // The game's own renderer draws its panels for its own widths only.
        if (_gpu && std::sscanf(setting(kWidescreen).c_str(), "%2d:%2d", &across, &down) == 2 &&
            3 * across > 4 * down) {
            player.setWidescreen(across, down);
            _screenWidth = GameProcess::widened(480, across, down);
        }
        // Black while it starts.
        if (_gpu)
            _scenes.draw(nullptr, _screen);
        else
            _sys.updateScreen(_screen);
        const Error err = play(player);
        // Before the player goes: the handshake calls it.
        _sys.setPauseHandshake({});
        return err;
    }

private:
    Error play(Player &player) {
        using Clock = std::chrono::steady_clock;
        Clock::time_point sampled = Clock::now();
        bool steering = false; // the mouse is the flight stick
        bool focused = true;
        player.joystick(_stick.sample(nullptr, 0));
        player.start();
        while (true) {
            GamepadState pad;
            const bool flying = player.flying();
            const bool steers = flying && _stick.mouseSteers(_sys.readGamepad(0, pad));
            if (steers != steering) {
                steering = steers;
                _sys.setRelativeMouse(steering);
                _sys.setMouseConfinementAllowed(steering);
            }
            if (!flying || !focused)
                _stick.release();
            FlightControls::Output out;
            _controls.setFlight(flying, steering, out);
            Event ev;
            while (_sys.pollEvent(ev)) {
                const bool toLauncher = ev.type == EventType::kReturnToLauncher;
                if (toLauncher || ev.type == EventType::kQuit) {
                    if (confirmQuit(toLauncher))
                        return Error::success();
                    continue;
                }
                if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
                    focused = ev.type == EventType::kFocusGained;
                    _stick.release();
                }
                // In the GPU's frame, larger than the game's: back in the
                // game's pixels, its movement too.
                if (_gpu) {
                    ev.mouseX /= _scale;
                    ev.mouseY /= _scale;
                    ev.moveX /= float(_scale);
                    ev.moveY /= float(_scale);
                }
                if (_left)
                    ev.mouseX = std::clamp(ev.mouseX - _left, 0, _screen.w - 2 * _left - 1);
                const bool heldBack = _controls.event(ev, out);
                take(player, out);
                if (heldBack)
                    continue;
                if (flying)
                    _stick.event(ev, steering);
                // What steers isn't the game's pointer too; a button let go
                // is, in case it was pressed there.
                if (!steering || (ev.type != EventType::kMouseMove && ev.type != EventType::kMouseDown))
                    player.input(ev);
            }
            const Clock::time_point now = Clock::now();
            steer(player, std::chrono::duration<float>(now - sampled).count(), focused, out);
            sampled = now;
            show(player);
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            std::string error;
            if (player.finished(error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            // The window's events are looked at between the game's frames.
            player.waitForFrame(std::chrono::milliseconds(5));
        }
    }

    // Passes on what the changed commands made of the player's inputs.
    void take(Player &player, FlightControls::Output &out) {
        for (const Event &ev : out.stick)
            _stick.event(ev, true);
        for (const Event &ev : out.game)
            player.input(ev);
        out = {};
    }

    // Gives the game its joystick as it is now, `seconds` after the last time.
    void steer(Player &player, float seconds, bool focused, FlightControls::Output &out) {
        GamepadState pad;
        if (!focused || !_sys.readGamepad(0, pad))
            pad = {};
        _controls.controller(pad, out);
        take(player, out);
        player.joystick(_stick.sample(&pad, seconds));
        player.setForceFeedback(pad.forceFeedback);
        push(pad.forceFeedback && player.flying() ? player.force() : GamepadForce{});
    }

    // Has the controller give these forces: as they change, no oftener than
    // a wireless one keeps up with, and now and again while they last, in
    // case it lost them.
    void push(const GamepadForce &force) {
        const uint64_t now = _sys.getMillis();
        const bool none = force == GamepadForce{};
        if (force == _force ? none || now - _forceSentMs < 250 : !none && now - _forceSentMs < 16)
            return;
        _sys.setGamepadForce(force);
        _force = force;
        _forceSentMs = now;
    }

    void show(Player &player) {
        int width = 0;
        int height = 0;
        std::shared_ptr<const x86::DirectX::Scene> scene;
        if (!player.frame(_pixels, width, height, scene) || width <= 0 || height <= 0)
            return;
        // In widescreen the game's screens, 640 by 480, stay in the middle,
        // black beside them.
        const int across = !scene && width == 640 && height == 480 ? std::max(width, _screenWidth) : width;
        if (across != _screen.w || height != _screen.h)
            resize(across, height);
        else if (across != width || _left)
            std::fill(_screen.pixels.begin(), _screen.pixels.end(), uint8_t(0));
        _left = (across - width) / 2;
        // 0xAARRGGBB to R, G, B, A in memory; the alpha is 0 where the scene
        // shows through.
        for (int y = 0; y < height; ++y) {
            uint8_t *row = _screen.row(y) + size_t(_left) * 4;
            const uint32_t *from = &_pixels[size_t(y) * size_t(width)];
            for (int x = 0; x < width; ++x, row += 4) {
                row[0] = uint8_t(from[x] >> 16);
                row[1] = uint8_t(from[x] >> 8);
                row[2] = uint8_t(from[x]);
                row[3] = scene ? uint8_t(from[x] >> 24) : 255;
            }
        }
        if (_gpu)
            _scenes.draw(scene.get(), _screen);
        else
            _sys.updateScreen(_screen);
    }

    // The window's picture for the game's at this size: on the GPU, where
    // that's asked for and there's one, `renderscale` times as large.
    void resize(int width, int height) {
        _scenes.setRenderer(nullptr);
        gfx::Renderer3D *renderer = nullptr;
        if (_gpu) {
            const std::string scale = setting(kRenderScale);
            _scale = scale.empty() ? 2 : std::clamp(std::atoi(scale.c_str()), 1, 4);
            const std::string samples = setting(kAntialiasing);
            if (!_sys.init3D(width * _scale, height * _scale, renderer) && renderer) {
                renderer->setMultisampling(samples == "off" ? 1 : samples == "2" ? 2 : 4);
                _scenes.setRenderer(renderer);
            }
        }
        _gpu = renderer != nullptr;
        if (!_gpu)
            _sys.initGraphics(width, height, PixelFormat::kRGBA32);
        _screen.create(width, height, PixelFormat::kRGBA32);
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): a mission under way would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. A mission under way will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    std::string commandLine() const {
        const std::string given = setting("commandline");
        if (setting(kOpeningMovies) != "0")
            return given;
        return given.empty() ? kSkipIntro : given + " " + kSkipIntro;
    }

    std::string setting(const char *key) const {
        const auto it = _target.settings.find(key);
        return it == _target.settings.end() ? std::string() : it->second;
    }

    System &_sys;
    GameTarget _target;
    FlightStick _stick;
    GamepadForce _force; // as last asked of the controller
    uint64_t _forceSentMs = 0;
    FlightControls _controls;
    x86::SceneGpu _scenes;
    bool _gpu = false;    // the picture is drawn on the GPU
    int _scale = 1;       // and is this many times the game's size
    int _screenWidth = 0; // in widescreen, how wide the picture is for the game's screens
    int _left = 0;        // where the game's frame is in the picture
    Surface _screen;
    std::vector<uint32_t> _pixels;
};

/** The engine as the launcher sees it. */
class XwingMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "xwing"; }
    const char *name() const override { return "X-Wing"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == kXwa)
            return {kXwaProgram};
        return {};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(dir); }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kXwa)
            return {};
        return {kXwaTitle, "", detectFromTable(id(), detectionTable(), dir).empty() ? "" : "1.0", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kXwa)
            return {};
        return {{"README.TXT", "Readme", ""},
                {"Alliance.rtf", "Troubleshooting Guide", ""},
                {"JOYSTICK.TXT", "Keyboard and Joystick Commands", ""},
                {"License.txt", "License", ""}};
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(detectionTable(), fallbackTable(), gameId, dir);
        if (gameId == kXwa)
            for (FileCheck &check : contentChecks(dir))
                checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &settings) const override {
        if (gameId != kXwa || detectGames(dir).empty())
            return {};
        return missingDiscs(findCds(dir, settings));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return xwing::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return xwing::addToImport(plan, source, message);
    }

    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path &) const override {
        if (gameId != kXwa)
            return {};
        GameOption movies;
        movies.key = kOpeningMovies;
        movies.label = "Opening Movies";
        movies.tooltip = "Play the logos and the opening movie as the game starts. Escape skips each of them.";
        return {movies};
    }

    std::vector<GameOption> engineOptions() const override {
        GameOption mouse;
        mouse.key = "mousestick";
        mouse.label = "Fly with the Mouse";
        mouse.tooltip = "The mouse as the flight stick: moved to steer, its left button to fire and its right to roll. "
                        "Where it doesn't steer, it's the game's own, for looking around the cockpit (Scroll Lock).";
        mouse.choices = {{"auto", "Without a Controller"}, {"always", "Always"}, {"never", "Never"}};
        GameOption drawing;
        drawing.key = kDrawing;
        drawing.label = "3D Drawing";
        drawing.tooltip = "As the game draws it: by its own renderer, or by Direct3D if its options have 3D "
                          "acceleration on. On the graphics card, that option is turned on, and stays on.";
        drawing.choices = {{"software", "As the Game's Options Say"}, {"gpu", "On the Graphics Card"}};
        GameOption size;
        size.key = kRenderScale;
        size.label = "Picture Size";
        size.tooltip = "With the 3D on the graphics card, the game's picture drawn at this many times its size: the "
                       "same view with finer 3D. Text and gauges the game draws itself are enlarged as they are.";
        size.choices = {
            {"2", "2x (1280x960)"}, {"1", "1x (640x480)"}, {"3", "3x (1920x1440)"}, {"4", "4x (2560x1920)"}};
        GameOption smoothing;
        smoothing.key = kAntialiasing;
        smoothing.label = "Anti-aliasing";
        smoothing.tooltip = "With the 3D on the graphics card, the edges of its polygons smoothed by multisampling, "
                            "as far as the card can.";
        smoothing.choices = {{"4", "4x"}, {"2", "2x"}, {"off", "Off"}};
        GameOption wide;
        wide.key = kWidescreen;
        wide.label = "Widescreen";
        wide.tooltip =
            "With the 3D on the graphics card, flight in a wider picture, seeing more at the sides, as tall as it is "
            "at 4:3. The game's menus, briefings and movies stay 4:3 in the middle.";
        wide.choices = {{"off", "Off (4:3)"}, {"16:9", "16:9"}, {"16:10", "16:10"}, {"21:9", "21:9"}};
        return {mouse, drawing, size, smoothing, wide};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.manualPause = true;
        caps.pauseRestriction = "A multiplayer game can't be paused: the others go on.";
        caps.actionBindings = gameId == kXwa;
        if (caps.actionBindings) {
            caps.joystickEventMode = JoystickEventMode::kRaw;
            caps.nativeControls = NativeControls::kLimited;
            caps.nativeControlsNotice =
                "Its Game Controller Options set what a joystick's buttons do. They still set it for the buttons of "
                "each command left as it was here, and what the first two do, which Fire and Roll press.";
        }
        caps.resumeRestriction = "Reluva runs the game's own program; pick up a pilot's campaign from its own menu.";
        caps.fpsRestriction = "The game paces its own frames; a second limit on top would upset its timing.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kXwa ? flightActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<XwingEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::xwing

namespace reluva {

const MetaEngine &xwingMetaEngine() {
    static const xwing::XwingMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
