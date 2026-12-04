// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// NetImmerse engine, for games built on Numerical Design's NetImmerse,
// starting with LEGO Alpha Team (docs/engines/netimmerse/README.md). Clean-room:
// everything comes from the games' data, observing them run, or study of
// owned executables; never from NetImmerse SDK source. See CONTRIBUTING.md.
//
// LEGO Alpha Team is played by running its own program in the x86
// interpreter (alphateam/player.h), after the CD's intro movie if it's
// beside the game (video/movie.h). Its data viewer is in pages/, for
// reluva-viewer.

#include "engines/engine.h"
#include "engines/netimmerse/alphateam/player.h"
#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"
#include "common/input_actions.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include "video/movie.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva {

namespace {

// Built with `reluva --hash`: each entry needs the size and the MD5 of the
// first kDetectionHashBytes bytes.
//
// Detection keys on the language's archive, which also tells the languages
// apart; the executable, which a patch would replace, is only required to
// exist. See docs/engines/netimmerse/games/legoalphateam/formats/install.md.
const std::vector<GameVariant> kVariants = {
    // English Windows retail CD, volume LEGOATEN (October 2026).
    {"legoalphateam",
     "LEGO Alpha Team",
     "en",
     "windows",
     {{"Locale_en.pac", "333f2476ec15acf658af87f09dcbca43", 82323720}, {"LEGOATeam.exe", "", -1}}},
};

// The same game by file names alone, for releases whose hashes aren't in
// kVariants yet (other languages, patches). Used only when nothing there
// matches.
const std::vector<GameVariant> kFallback = {
    {"legoalphateam",
     "LEGO Alpha Team (unknown release)",
     "",
     "windows",
     {{"LEGOATeam.exe", "", -1}, {"Bhvr.pac", "", -1}}},
};

// Map to the host's documented input interface, rather than guessing
// mission-specific commands or changing the original executable.
std::vector<InputAction> pointerActions() {
    return {{"pointer_left", "Pointer left", "pointer", {"axis:0-"}, true},
            {"pointer_right", "Pointer right", "pointer", {"axis:0+"}, true},
            {"pointer_up", "Pointer up", "pointer", {"axis:1-"}, true},
            {"pointer_down", "Pointer down", "pointer", {"axis:1+"}, true},
            {"left_click", "Left mouse button / drag", "pointer", {"pad:GamepadFaceDown"}, false},
            {"right_click", "Right mouse button", "pointer", {"pad:GamepadFaceRight"}, false},
            {"middle_click", "Middle mouse button", "pointer", {}, false},
            {"wheel_up", "Mouse wheel up", "pointer", {"pad:GamepadDpadUp"}, false},
            {"wheel_down", "Mouse wheel down", "pointer", {"pad:GamepadDpadDown"}, false},
            {"enter", "Enter", "pointer", {"pad:GamepadStart"}, false},
            {"escape", "Escape", "pointer", {"pad:GamepadBack"}, false},
            {"space", "Space", "pointer", {"pad:GamepadFaceLeft"}, false}};
}

class PointerInput {
public:
    using Player = netimmerse::alphateam::Player;
    explicit PointerInput(const std::map<std::string, std::string> &settings) {
        auto actions = pointerActions();
        for (auto &action : actions) {
            action.exclusive = true;
            const auto it = settings.find("binding." + action.context + "." + action.id);
            if (it != settings.end()) {
                const auto tokens = input::bindings(it->second);
                _reserved.insert(_reserved.end(), tokens.begin(), tokens.end());
            }
        }
        _resolver.configure(actions, settings);
        _resolver.setContext("pointer");
    }

    void event(Player &player, const Event &ev) {
        if (ev.type == EventType::kFocusLost || ev.type == EventType::kFocusGained) {
            release(player);
            _focused = ev.type == EventType::kFocusGained;
            return;
        }
        if (!_focused)
            return;
        _resolver.event(ev);
        if (ev.type == EventType::kMouseDown || ev.type == EventType::kMouseUp) {
            const int i = mouseIndex(ev.button);
            if (i >= 0) {
                const char *tokens[] = {"mouse:left", "mouse:right", "mouse:middle"};
                _nativeMouse[i] = ev.type == EventType::kMouseDown &&
                                  !input::reservesNativeBinding(_reserved, tokens[i], {});
                sendMouse(player, i);
                return;
            }
        }
        if (ev.type == EventType::kKeyDown || ev.type == EventType::kKeyUp) {
            const bool down = ev.type == EventType::kKeyDown;
            if (input::reservesNativeKey(_reserved, ev.key))
                return;
            if (down)
                _nativeKeys.insert(ev.key);
            else
                _nativeKeys.erase(ev.key);
            for (int i = 0; i < 3; ++i)
                if (ev.key == keyFor(i)) {
                    sendKey(player, i, ev.repeat);
                    return;
                }
        }
        if (ev.type == EventType::kMouseMove) {
            Event native = ev;
            native.moveX = input::unreservedMouseMotion(_reserved, 'x', ev.moveX);
            native.moveY = input::unreservedMouseMotion(_reserved, 'y', ev.moveY);
            if (native.moveX || native.moveY)
                player.input(native);
            return;
        }
        if (ev.type == EventType::kMouseWheel &&
            input::reservesNativeBinding(_reserved, ev.wheelY > 0 ? "wheel:up" : "wheel:down", {})) {
            return;
        }
        player.input(ev);
    }

    void update(System &sys, Player &player, uint64_t now) {
        const float dt = _last ? std::min(.05f, float(now - _last) / 1000.0f) : 0.0f;
        _last = now;
        if (!_focused)
            return;
        input::BindingAliases aliases;
        if (sys.normalizedJoystickEvents())
            for (int i = 0; i < 2; ++i)
                input::addNormalizedEventAliases(aliases, i);
        _resolver.setBindingAliases(aliases);
        for (int i = 0; i < 2; ++i) {
            GamepadState state;
            _resolver.controller(i, sys.readGamepad(i, state) ? &state : nullptr);
        }
        bool neutral = true;
        for (const auto &a : pointerActions())
            neutral &= std::abs(_resolver.value(a.id)) < .05f;
        if (!_armed)
            _armed = neutral;
        auto value = [&](const char *id) {
            return _armed ? std::clamp(std::abs(_resolver.value(id)), 0.0f, 1.0f) : 0.0f;
        };
        // Relative movement is integrated in real seconds, independent of
        // the interpreter's rendering rate. Native mouse movement is additive.
        Event move;
        move.type = EventType::kMouseMove;
        move.moveX = 480 * dt * (value("pointer_right") - value("pointer_left"));
        move.moveY = 480 * dt * (value("pointer_down") - value("pointer_up"));
        if (move.moveX || move.moveY)
            player.input(move);
        const char *mouseIds[] = {"left_click", "right_click", "middle_click"};
        const char *keyIds[] = {"enter", "escape", "space"};
        for (int i = 0; i < 3; ++i) {
            _mappedMouse[i] = value(mouseIds[i]) != 0;
            sendMouse(player, i);
            _mappedKeys[i] = value(keyIds[i]) != 0;
            sendKey(player, i, false);
        }
        const bool up = value("wheel_up") != 0;
        const bool down = value("wheel_down") != 0;
        const int wheel = int(up && !_wheelUp) - int(down && !_wheelDown);
        if (wheel) {
            Event ev;
            ev.type = EventType::kMouseWheel;
            ev.wheelY = wheel;
            player.input(ev);
        }
        _wheelUp = up;
        _wheelDown = down;
        _resolver.beginFrame();
    }

    void release(Player &player) {
        _resolver.clear();
        _armed = false;
        _last = 0;
        for (int i = 0; i < 3; ++i) {
            _nativeMouse[i] = _mappedMouse[i] = false;
            sendMouse(player, i);
            _mappedKeys[i] = false;
        }
        for (uint32_t k : _nativeKeys) {
            if (k == keyFor(0) || k == keyFor(1) || k == keyFor(2))
                continue;
            Event ev;
            ev.type = EventType::kKeyUp;
            ev.key = k;
            player.input(ev);
        }
        _nativeKeys.clear();
        for (int i = 0; i < 3; ++i)
            sendKey(player, i, false);
        _wheelUp = _wheelDown = false;
    }

private:
    static int mouseIndex(MouseButton button) {
        return button == MouseButton::kLeft     ? 0
               : button == MouseButton::kRight  ? 1
               : button == MouseButton::kMiddle ? 2
                                                : -1;
    }
    static uint32_t keyFor(int i) { return i == 0 ? key::kReturn : i == 1 ? key::kEscape : key::kSpace; }
    void sendMouse(Player &player, int i) {
        const bool down = _nativeMouse[i] || _mappedMouse[i];
        if (down == _sentMouse[i])
            return;
        Event ev;
        ev.type = down ? EventType::kMouseDown : EventType::kMouseUp;
        ev.button = i == 0 ? MouseButton::kLeft : i == 1 ? MouseButton::kRight : MouseButton::kMiddle;
        player.input(ev);
        _sentMouse[i] = down;
    }
    void sendKey(Player &player, int i, bool repeat) {
        const bool down = _nativeKeys.count(keyFor(i)) || _mappedKeys[i];
        if (down == _sentKeys[i] && !(repeat && down))
            return;
        Event ev;
        ev.type = down ? EventType::kKeyDown : EventType::kKeyUp;
        ev.key = keyFor(i);
        ev.repeat = repeat;
        player.input(ev);
        _sentKeys[i] = down;
    }
    input::Resolver _resolver;
    std::vector<std::string> _reserved;
    std::set<uint32_t> _nativeKeys;
    bool _nativeMouse[3] = {};
    bool _mappedMouse[3] = {};
    bool _sentMouse[3] = {};
    bool _mappedKeys[3] = {};
    bool _sentKeys[3] = {};
    bool _focused = true;
    bool _armed = false;
    bool _wheelUp = false;
    bool _wheelDown = false;
    uint64_t _last = 0;
};

class NetImmerseEngine : public Engine {
public:
    NetImmerseEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        if (!fs::findFile(_target.path, "LEGOATeam.exe"))
            return Error::fail("LEGO Alpha Team's program, LEGOATeam.exe, isn't in " + _target.path.string());
        // One mixer for the movie and the game; without an audio device
        // nothing plays.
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
        // The CD's intro movie first, if it's been copied beside the game
        // (the installer leaves it on the CD); a key or click skips it.
        if (const auto intro = fs::findFile(_target.path, "lmiintro.avi")) {
            bool quit = false;
            if (Error err = video::playMovie(_sys, _audioOut ? _mixer.get() : nullptr, *intro, quit))
                std::fprintf(stderr, "%s\n", err.message.c_str());
            if (quit)
                return Error::success();
        }
        return play();
    }

private:
    // The game, until it ends or the player leaves. The mouse is held by
    // the window (the game reads its movement and draws its own pointer).
    Error play() {
        netimmerse::alphateam::Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr);
        PointerInput input(_target.settings);
        player.start();
        int width = 640;
        int height = 480;
        auto screen = [&] {
            _sys.initGraphics(width, height, PixelFormat::kRGBA32);
            _screen.create(width, height, PixelFormat::kRGBA32);
            _sys.setMouseCursorVisible(false);
            _sys.setRelativeMouse(true);
        };
        screen();
        _sys.updateScreen(_screen); // black while it loads
        std::vector<uint32_t> pixels;
        // The game's frames a second, in the window's title: those it
        // shows (flips), counted over each second.
        uint64_t rateFrom = _sys.getMillis();
        uint64_t rateFrames = player.framesShown();
        auto showRate = [&](const std::string &rate) {
            _sys.setWindowTitle("Reluva - " + _target.description + (rate.empty() ? "" : " - " + rate));
        };
        showRate("");
        while (true) {
            if (const uint64_t now = _sys.getMillis(); now - rateFrom >= 1000) {
                const uint64_t frames = player.framesShown();
                char rate[48];
                std::snprintf(rate, sizeof rate, "%.1f frames a second",
                              double(frames - rateFrames) * 1000.0 / double(now - rateFrom));
                showRate(frames > 0 ? rate : "");
                rateFrom = now, rateFrames = frames;
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    input.release(player);
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                input.event(player, ev);
            }
            input.update(_sys, player, _sys.getMillis());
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
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            bool ended = false;
            std::string error;
            if (player.finished(ended, error))
                return error.empty() ? Error::success() : Error::fail(_target.description + " stopped: " + error);
            _sys.delayMillis(5);
        }
    }

    // Whether to leave after the window was closed (or, `toLauncher`,
    // Ctrl+F5 was pressed): the player is asked, as what the game hasn't
    // saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. Anything since the game last saved (it saves on finishing a "
                                    "mission, and on leaving through its Exit Game) will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
};

class NetImmerseMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "netimmerse"; }
    const char *name() const override { return "NetImmerse"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        return found.empty() ? detectFromTable(id(), kFallback, dir) : found;
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "legoalphateam";
        if (caps.actionBindings)
            caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameplayCapabilities(gameId).actionBindings ? pointerActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NetImmerseEngine>(system, target);
    }
};

} // namespace

const MetaEngine &netImmerseMetaEngine() {
    static const NetImmerseMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
