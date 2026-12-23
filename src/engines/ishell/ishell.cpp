// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine.

#include "audio/mixer.h"
#include "common/log.h"
#include "engines/engine.h"
#include "engines/ishell/controls.h"
#include "engines/ishell/detection.h"
#include "engines/ishell/game/cursors.h"
#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"
#include "common/settings.h"

#include <algorithm>
#include <array>

namespace reluva::ishell {

namespace {

const char *const kGameId = "crystalkey";

// What a title begins with, by its Applic.run's MainURL.
const char *const kFirstDocument = "Content/001_Main.k";

/** The game running, until the player or the title itself quits. */
class IshellEngine : public Engine, private Host {
public:
    IshellEngine(System &system, const GameTarget &target)
        : _sys(system), _target(target), _runtime(*this),
          _controls(target.settings, Runtime::kWidth, Runtime::kHeight) {}

    Error run() override {
        if (Error err = _runtime.open(_target.path, _target.savePath))
            return err;
        if (Error err = _sys.initGraphics(Runtime::kWidth, Runtime::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
        _cursors.load(_target.path);
        // The pointer is drawn on the screen, as a controller moves it too.
        _sys.setMouseCursorVisible(false);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        // Without sound the game plays on silent.
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        _runtime.setMixer(heard ? &mixer : nullptr);
        _sys.setTextInput(true); // a saved game's name is typed
        _runtime.start(kFirstDocument);
        while (!_quit && !_runtime.ended()) {
            pollEvents();
            applyControls();
            _runtime.idle();
            for (const std::string &text : _runtime.takeReports())
                log::warning("ishell: %s", text.c_str());
            show(_runtime.screen());
            _sys.delayMillis(1);
        }
        _sys.setTextInput(false);
        _runtime.setMixer(nullptr);
        if (heard)
            _sys.stopAudio();
        return Error::success();
    }

private:
    void present(const Surface &screen) override { show(screen); }
    double now() override { return double(_sys.getMillis()); }
    void wait(int milliseconds) override {
        pollEvents();
        _sys.delayMillis(uint32_t(milliseconds));
    }
    bool leaving() override { return _quit; }

    // What's pressed meanwhile is kept, and reaches the title at the next turn.
    void pollEvents() {
        Event event;
        while (_sys.pollEvent(event)) {
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                _quit = true;
            else
                _controls.event(event);
        }
    }

    void applyControls() {
        std::array<GamepadState, 2> states;
        std::array<const GamepadState *, 2> pads{};
        for (int player = 0; player < 2; player++)
            if (_sys.readGamepad(player, states[size_t(player)]))
                pads[size_t(player)] = &states[size_t(player)];
        const double time = now();
        // A turn held up by a film or a load isn't a long push of the stick.
        constexpr double kLongestTurn = 100;
        _controls.step(pads, float(std::min(time - _steppedAt, kLongestTurn) / 1000));
        _steppedAt = time;
        _controls.setTyping(_runtime.typing());

        const int x = _controls.x();
        const int y = _controls.y();
        if (x != _x || y != _y) {
            _x = x;
            _y = y;
            if (_pressed)
                _runtime.mouseDragged(x, y);
        }
        // Held still, the pointer can still be over something else, as what's under it changes.
        if (!_pressed)
            _runtime.mouseOver(x, y);
        for (const bool down : _controls.takeClicks()) {
            if (down)
                _runtime.mouseDown(x, y);
            else if (_pressed)
                _runtime.mouseUp(x, y);
            _pressed = down;
        }
        for (const char c : _controls.takeKeys())
            _runtime.keyDown(c);
        _runtime.zoom(_controls.zoom());
    }

    void show(const Surface &screen) {
        const Cursor *cursor = _runtime.cursorShown() ? _cursors.find(_runtime.cursor(), now()) : nullptr;
        if (!cursor || cursor->empty()) {
            _sys.updateScreen(screen);
            return;
        }
        _shown = screen;
        const int left = _controls.x() - cursor->hotX;
        const int top = _controls.y() - cursor->hotY;
        for (int y = std::max(0, -top); y < cursor->h && top + y < _shown.h; y++)
            for (int x = std::max(0, -left); x < cursor->w && left + x < _shown.w; x++)
                if (const uint8_t *from = cursor->pixel(x, y); from[3] >= 128)
                    std::copy_n(from, 3, _shown.row(top + y) + ptrdiff_t(left + x) * 4);
        _sys.updateScreen(_shown);
    }

    System &_sys;
    GameTarget _target;
    Runtime _runtime;
    Cursors _cursors;
    Controls _controls;
    Surface _shown; // the screen with the pointer on it
    double _steppedAt = 0;
    int _x = -1;
    int _y = -1;
    bool _pressed = false;
    bool _quit = false;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making an IshellEngine to run one.
 */
class IshellMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "ishell"; }
    const char *name() const override { return "iShell"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"The Crystal Key v11.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "The Crystal Key";
        if (!detectFromTable(id(), variants(), dir).empty()) {
            title.version = "1.1";
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"Readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectGame(id(), dir);
        if (!found.empty() && !ishell::missingParts(dir).empty())
            found.front().description += " (without its CDs: import it with them to play)";
        return found;
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? ishell::missingParts(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return ishell::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return ishell::addToImport(id(), plan, file, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.resumeRestriction = "The Crystal Key isn't played yet";
        caps.pauseRestriction = "The Crystal Key isn't played yet";
        caps.fpsRestriction = "The Crystal Key isn't played yet";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? playActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<IshellEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::ishell

namespace reluva {

const MetaEngine &ishellMetaEngine() {
    static const ishell::IshellMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
