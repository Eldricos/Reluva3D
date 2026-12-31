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
#include "engines/tgb/detection.h"
#include "engines/tgb/formats/picture.h"
#include "engines/tgb/program.h"

#include <algorithm>
#include <ctime>
#include <utility>

namespace reluva::tgb {

namespace {

const char *const kGameId = "majestymanor";

constexpr uint32_t kFrame = 16;         // milliseconds, at least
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
    TgbEngine(System &system, GameTarget target) : _system(system), _target(std::move(target)) {}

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
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool isHeard = !audio::startMixerOutput(_system, mixer); // without sound it plays on silently
        if (isHeard)
            options.mixer = &mixer;
        const AudioEnd audioEnd{_system, isHeard};

        Program program(std::move(options));
        const PointerRestore pointerRestore{_system};
        _frameStart = _system.getMillis();
        if (!program.start())
            return Error::fail("The game's first script, main.cs, can't be run.");
        uint64_t last = _frameStart = _system.getMillis();
        while (!program.machine().hasQuit()) {
            if (!handleEvents(program))
                break;
            const uint64_t now = _frameStart = _system.getMillis();
            program.advance(uint32_t(std::min(now - last, kLongestStep)));
            last = now;
            program.draw(screen);
            _system.updateScreen(screen);
            showPointer(program.pointer());
            _system.setTextInput(program.takesText());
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
                program.handle(event);
            else if (_system.confirmQuit(_target.description +
                                             " is still running. What the game hasn't saved will be lost.\n\n" +
                                             (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                         toLauncher))
                return false;
        }
        return true;
    }

    void showPointer(Cursor pointer) {
        if (pointer == _pointer)
            return;
        _pointer = std::move(pointer);
        _system.setMouseCursorVisible(!_pointer.empty());
        if (!_pointer.empty())
            _system.setMouseCursor(&_pointer);
    }

    System &_system;
    GameTarget _target;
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
        caps.resumeRestriction = "The game keeps its own players and saves, and goes on with them from its menu.";
        caps.pauseRestriction = "Pausing hasn't been checked with this game yet.";
        caps.fpsRestriction = "Other frame rates haven't been checked with this game yet.";
        return caps;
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
