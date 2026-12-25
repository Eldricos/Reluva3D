// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Sierra's Adventure Game Interpreter: the engine's MetaEngine, and its Engine.

#include "engines/agi/controls.h"
#include "engines/agi/detection.h"
#include "engines/agi/game/interpreter.h"
#include "engines/engine.h"

#include <algorithm>

namespace reluva::agi {

namespace {

/** The game running, until the player or the game itself quits. */
class AgiEngine : public Engine, private Host {
public:
    AgiEngine(System &system, const GameTarget &target)
        : _sys(system), _target(target), _controls(target.settings), _game(*this, uint16_t(system.getMillis())) {}

    Error run() override {
        if (Error err = _game.open(_target.path))
            return err;
        if (Error err = _sys.initGraphics(kScreenWidth, kScreenHeight, PixelFormat::kCLUT8))
            return err;
        _sys.setPalette(kColours.data(), 0, int(kColours.size()));
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.setTextInput(true); // the player's name is typed
        _next = _sys.getMillis();
        const Error err = _game.run();
        _sys.setTextInput(false);
        return err;
    }

private:
    bool nextTick(const Surface &screen) override {
        constexpr uint64_t kTick = 1000 / kTicksPerSecond;
        constexpr uint64_t kMostBehind = 4 * kTick;
        constexpr uint64_t kPollEvery = 5;
        _sys.updateScreen(screen);
        _next += kTick;
        // After a hold-up the game goes on from where it was, rather than catch up.
        if (const uint64_t now = _sys.getMillis(); now > _next + kMostBehind)
            _next = now;
        while (takeInput()) {
            const uint64_t now = _sys.getMillis();
            if (now >= _next)
                break;
            _sys.delayMillis(uint32_t(std::min(_next - now, kPollEvery)));
        }
        return !_quit;
    }

    // False when the player is leaving.
    bool takeInput() {
        _controls.setTyping(_game.typing());
        Event event;
        while (_sys.pollEvent(event)) {
            if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
                _quit = true;
            else
                _controls.event(event, _game.input());
        }
        std::array<GamepadState, 2> states;
        std::array<const GamepadState *, 2> pads{};
        for (int player = 0; player < 2; ++player)
            if (_sys.readGamepad(player, states[size_t(player)]))
                pads[size_t(player)] = &states[size_t(player)];
        _controls.step(pads, _game.input());
        return !_quit;
    }

    System &_sys;
    GameTarget _target;
    Controls _controls;
    Interpreter _game;
    uint64_t _next = 0; // when the next tick is due, in milliseconds
    bool _quit = false;
};

/** The engine as the launcher sees it. */
class AgiMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "agi"; }
    const char *name() const override { return "AGI"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMotherGooseId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyGame(motherGooseFiles(), dir);
    }

    // The interpreter: a DOS program, with no icon to find in it.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kMotherGooseId ? std::vector<std::string>{"agi"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kMotherGooseId)
            return {};
        const auto found = detect(dir);
        const bool english = !found.empty() && found[0].language == "en";
        return {"Mixed-Up Mother Goose", "", "", english ? "English" : ""};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kMotherGooseId)
            return caps;
        // Its menus have none: Special holds the sound, the monitor and the joystick.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.resumeRestriction = "Reluva can't save or load this game yet.";
        caps.pauseRestriction = "Pausing hasn't been tried with this game yet.";
        caps.fpsRestriction = "The game moves in steps of its own, as fast as its Speed menu says.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kMotherGooseId ? playActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<AgiEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::agi

namespace reluva {

const MetaEngine &agiMetaEngine() {
    static const agi::AgiMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
