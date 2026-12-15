// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phoenix VR: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine, which plays
// the game from its logos.

#include "audio/mixer.h"
#include "common/log.h"
#include "engines/engine.h"
#include "engines/phoenixvr/detection.h"
#include "engines/phoenixvr/game/game.h"
#include "engines/phoenixvr/game/movie.h"

#include <cmath>

namespace reluva::phoenixvr {

namespace {

// The game steps as fast as it draws (0x43a9b5), and its turning speeds are
// a step's; 30 steps a second is what it was made to look right at *(guessed)*.
constexpr uint64_t kStepMs = 33;

/**
 * The game running: its logos, its main menu and its five levels, until
 * the player quits.
 */
class PhoenixvrEngine : public Engine {
public:
    PhoenixvrEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (Error err = _sys.initGraphics(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
        audio::Mixer mixer(_sys.audioRate());
        // Without sound the game plays on silent.
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        _game.setMixer(heard ? &mixer : nullptr);
        _game.setMoviePlayer(
            [this, &mixer, heard](const std::filesystem::path &file) { playMovie(file, heard ? &mixer : nullptr); });
        _game.setSaveFolder(_target.savePath);
        _sys.setRelativeMouse(true);
        const Error err = playGame();
        _sys.setRelativeMouse(false);
        _game.setMoviePlayer({});
        _game.setMixer(nullptr);
        if (heard)
            _sys.stopAudio();
        return err;
    }

private:
    /**
     * The game as game.exe runs it (0x427440, 0x40b470): the logos, then over
     * and over the main menu's script and, once it ends, the levels from the
     * first or the one a game was loaded in, each when the one before ends
     * (0x40b580), until a script or the player quits.
     */
    Error playGame() {
        if (Error err = _game.start(_target.path, "", "Logos.lst"))
            log::warning("phoenixvr: %s", err.message.c_str());
        else
            play();
        while (!_quit && !_game.quitAsked()) {
            if (Error err = _game.start(_target.path, "", "Script.lst"))
                return err;
            _game.display(Panels::kMainMenu, true);
            play();
            if (_quit || _game.quitAsked())
                break;
            int level = 0;
            if (_game.loadPending())
                level = _game.level();
            else
                _game.newGame();
            while (level < Game::kLevels && !_quit && !_game.quitAsked() && !_game.menuAsked()) {
                if (Error err = _game.start(_target.path, "level" + std::to_string(level + 1)))
                    return err;
                play();
                _game.endLevel();
                // A game loaded from another level has set the one before its own.
                level = _game.level() + 1;
            }
        }
        return Error::success();
    }

    /** Plays the script started until it ends, or the window is closed or Esc pressed. */
    void play() {
        logReports();
        Surface screen;
        screen.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
        uint64_t next = _sys.getMillis();
        bool clicked = false;
        bool left = false;
        bool right = false;
        // A button pressed since the last step counts as held in it, though let go since.
        bool pressedLeft = false;
        bool pressedRight = false;
        float moveX = 0;
        float moveY = 0;
        while (!_quit && !_game.ended() && !_game.quitAsked()) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape)) {
                    _quit = true;
                } else if (ev.type == EventType::kMouseMove) {
                    moveX += ev.moveX;
                    moveY += ev.moveY;
                    const float dx = std::trunc(moveX);
                    const float dy = std::trunc(moveY);
                    _game.moveMouse(int(dx), int(dy));
                    moveX -= dx;
                    moveY -= dy;
                } else if (ev.type == EventType::kMouseDown &&
                           (ev.button == MouseButton::kLeft || ev.button == MouseButton::kRight)) {
                    // Either button clicks, as the game's window takes both (0x437dc0).
                    clicked = true;
                    (ev.button == MouseButton::kLeft ? left : right) = true;
                    (ev.button == MouseButton::kLeft ? pressedLeft : pressedRight) = true;
                } else if (ev.type == EventType::kMouseUp) {
                    if (ev.button == MouseButton::kLeft)
                        left = false;
                    else if (ev.button == MouseButton::kRight)
                        right = false;
                }
            }
            const uint64_t now = _sys.getMillis();
            if (now >= next) {
                _game.setButtons(left || pressedLeft, right || pressedRight);
                _game.step(clicked);
                pressedLeft = false;
                pressedRight = false;
                clicked = false;
                logReports();
                next = std::max(next + kStepMs, now);
                _game.draw(screen);
                _sys.updateScreen(screen);
            }
            _sys.delayMillis(1);
        }
    }

    /** Plays a movie to its end, or until Esc or the space bar (0x43c97c: keys 27 and 32). */
    void playMovie(const std::filesystem::path &file, audio::Mixer *mixer) {
        if (_quit)
            return;
        Movie movie;
        if (Error err = movie.open(file)) {
            log::warning("phoenixvr: %s", err.message.c_str());
            return;
        }
        Surface screen;
        screen.create(Game::kWidth, Game::kHeight, PixelFormat::kRGBA32);
        movie.start(mixer);
        const uint64_t start = _sys.getMillis();
        for (bool playing = true; playing;) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    _quit = true;
                else if (ev.type == EventType::kKeyDown && (ev.key == key::kEscape || ev.key == key::kSpace))
                    playing = false;
            }
            if (_quit)
                break;
            playing = movie.step(double(_sys.getMillis() - start) / 1000) && playing;
            movie.draw(screen);
            _sys.updateScreen(screen);
            _sys.delayMillis(5);
        }
        movie.stop();
    }

    void logReports() {
        for (const std::string &r : _game.takeReports())
            log::debug(1, "phoenixvr: %s", r.c_str());
    }

    System &_sys;
    GameTarget _target;
    Game _game;
    bool _quit = false;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a PhoenixvrEngine to run one.
 */
class PhoenixvrMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "phoenixvr"; }
    const char *name() const override { return "Phoenix VR"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return phoenixvr::planImport(id(), source);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PhoenixvrEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::phoenixvr

namespace reluva {

const MetaEngine &phoenixvrMetaEngine() {
    static const phoenixvr::PhoenixvrMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
