// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Torque Game Builder: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine,
// which runs the game's scripts (program.h) and shows their screen.

#include "audio/mixer.h"
#include "common/log.h"
#include "common/settings.h"
#include "common/system.h"
#include "engines/engine.h"
#include "engines/tgb/controls.h"
#include "engines/tgb/detection.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/majestymanor/players.h"
#include "engines/tgb/program.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <ctime>
#include <utility>

namespace reluva::tgb {

namespace {

const char *const kGameId = "majestymanor";

constexpr uint32_t kFrame = 4;          // milliseconds, at least
constexpr uint64_t kLongestStep = 1024; // that pass for the scripts at once, however long it's been
constexpr uint64_t kPatience = 10000;   // for a script that doesn't end

// The time now as "12 31 2026 07 05 28".
std::string localTime() {
    const std::time_t now = std::time(nullptr);
    std::tm local = {};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[32];
    return std::string(text, std::strftime(text, sizeof text, "%m %d %Y %H %M %S", &local));
}

class TgbEngine : public Engine {
public:
    TgbEngine(System &system, GameTarget target)
        : _system(system), _target(std::move(target)), _controls(_target.settings, kScreenWidth, kScreenHeight) {}

    Error run() override {
        ProgramOptions options;
        options.game = _target.path;
        options.written = _target.savePath;
        options.host = {writeLog, localTime, [] { return int32_t(std::time(nullptr)); },
                        [this] { return _system.getMillis() > _frameStart + kPatience; }};
        crypto::Key key;
        if (Error err = findCipherKey(_target.path, key))
            return err;
        options.key = key;
        if (Error err = _system.initGraphics(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32))
            return err;
        Surface screen;
        screen.create(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32);

        audio::Mixer mixer(_system.audioRate());
        const int volume = settings::volume(_target.settings, settings::kMasterVolume);
        mixer.setMasterVolume(_target.resumeSave.empty() ? volume : 0);
        const bool isHeard = !audio::startMixerOutput(_system, mixer); // without sound it plays on silently
        if (isHeard)
            options.mixer = &mixer;
        const AudioEnd audioEnd{_system, isHeard};

        Program program(std::move(options));
        const PointerRestore pointerRestore{_system};
        _frameStart = _system.getMillis();
        if (!program.start())
            return Error::fail("The game's first script, main.cs, can't be run.");
        if (!_target.resumeSave.empty()) {
            const bool isResumed = majestymanor::resume(program, _target.resumeSave, [&] {
                _frameStart = _system.getMillis();
                return handleEvents(program);
            });
            if (_hasLeft) {
                program.stop();
                return Error::success();
            }
            if (!isResumed)
                return Error::fail("The saved investigator can't be gone on with.");
            mixer.setMasterVolume(volume);
        }
        uint64_t last = _frameStart = _system.getMillis();
        while (!program.machine().hasQuit()) {
            if (!handleEvents(program))
                break;
            const uint64_t now = _frameStart = _system.getMillis();
            const auto step = uint32_t(std::min(now - last, kLongestStep));
            steer(program, step);
            program.advance(step);
            last = now;
            program.draw(screen);
            showPointer(program.pointer(), screen);
            _system.updateScreen(screen);
            _system.setTextInput(program.takesText());
            _controls.setTyping(program.takesText());
            const uint64_t passed = _system.getMillis() - now;
            _system.delayMillis(passed < kFrame ? uint32_t(kFrame - passed) : 1);
        }
        _frameStart = _system.getMillis();
        program.stop();
        return Error::success();
    }

private:
    // However the game ends, the system's pointer is back after it.
    struct PointerRestore {
        System &system;
        ~PointerRestore() {
            system.setTextInput(false);
            system.setMouseCursor(nullptr);
            system.setMouseCursorVisible(true);
        }
    };

    // The output stops before its mixer goes.
    struct AudioEnd {
        System &system;
        bool isHeard;
        ~AudioEnd() {
            if (isHeard)
                system.stopAudio();
        }
    };

    static void writeLog(Machine::Tone tone, const std::string &line) {
        if (tone == Machine::Tone::kPlain)
            log::debug(1, "%s", line.c_str());
        else
            log::warning("%s", line.c_str());
    }

    // False once the player leaves.
    bool handleEvents(Program &program) {
        Event event;
        while (_system.pollEvent(event)) {
            const bool toLauncher = event.type == EventType::kReturnToLauncher;
            if (!toLauncher && event.type != EventType::kQuit)
                give(program, event);
            else if (_system.confirmQuit(_target.description +
                                             " is still running. What the game hasn't saved will be lost.\n\n" +
                                             (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                         toLauncher)) {
                _hasLeft = true;
                return false;
            }
        }
        return true;
    }

    void give(Program &program, const Event &event) {
        std::vector<Event> events;
        _controls.event(event, events);
        for (const Event &given : events)
            program.handle(given);
    }

    // The controllers' part, over some milliseconds.
    void steer(Program &program, uint32_t milliseconds) {
        constexpr uint32_t kLongest = 100; // a wait for a room isn't a long push of the stick
        std::array<GamepadState, 2> states;
        std::array<const GamepadState *, 2> pads{};
        for (int player = 0; player < 2; player++)
            if (_system.readGamepad(player, states[size_t(player)]))
                pads[size_t(player)] = &states[size_t(player)];
        std::vector<Event> events;
        _controls.step(pads, float(std::min(milliseconds, kLongest)) / 1000, events);
        for (const Event &given : events)
            program.handle(given);
    }

    // The system's pointer, or the same drawn where a controller has moved it to.
    void showPointer(Cursor pointer, Surface &screen) {
        if (_controls.isSteered()) {
            drawPointer(pointer, screen);
            pointer = {};
        }
        if (pointer == _pointer)
            return;
        _pointer = std::move(pointer);
        _system.setMouseCursorVisible(!_pointer.empty());
        if (!_pointer.empty())
            _system.setMouseCursor(&_pointer);
    }

    void drawPointer(const Cursor &pointer, Surface &screen) const {
        const int left = _controls.x() - pointer.hotX;
        const int top = _controls.y() - pointer.hotY;
        for (int y = std::max(0, -top); y < pointer.h && top + y < screen.h; y++)
            for (int x = std::max(0, -left); x < pointer.w && left + x < screen.w; x++) {
                const uint8_t *const from = pointer.pixel(x, y);
                uint8_t *const to = screen.row(top + y) + ptrdiff_t(left + x) * 4;
                for (int part = 0; part < 3; part++)
                    to[part] = uint8_t((from[part] * from[3] + to[part] * (255 - from[3]) + 127) / 255);
            }
    }

    System &_system;
    GameTarget _target;
    Controls _controls;
    bool _hasLeft = false;
    Cursor _pointer;
    uint64_t _frameStart = 0;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing them, and making a TgbEngine to run one.
 */
class TgbMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "tgb"; }
    const char *name() const override { return "Torque Game Builder"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"GHOST Hunters.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "G.H.O.S.T. Hunters: The Haunting of Majesty Manor";
        if (!detectFromTable(id(), variants(), dir).empty())
            title.language = "English";
        return title;
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return tgb::planImport(id(), source);
    }

    Error verifyGameFiles(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        return tgb::verifyGameFiles(dir);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resume = true;
        // It has no controls menu: every control is Reluva's to bind.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.actionBindings = true;
        caps.manualPause = true;
        caps.maximumSafeFps = 240; // the whole game goes the same at any rate (systems/startup.md)
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == kGameId ? majestymanor::savedPlayers(target) : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? playActions() : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TgbEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::tgb

namespace reluva {

const MetaEngine &tgbMetaEngine() {
    static const tgb::TgbMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
