// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine.

#include "audio/mixer.h"
#include "common/log.h"
#include "engines/engine.h"
#include "engines/ishell/detection.h"
#include "engines/ishell/game/cursors.h"
#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"
#include "common/settings.h"

namespace reluva::ishell {

namespace {

const char *const kGameId = "crystalkey";

// What a title begins with, by its Applic.run's MainURL.
const char *const kFirstDocument = "Content/001_Main.k";

/** The game running, until the player or the title itself quits. */
class IshellEngine : public Engine, private Host {
public:
    IshellEngine(System &system, const GameTarget &target) : _sys(system), _target(target), _runtime(*this) {}

    Error run() override {
        if (Error err = _runtime.open(_target.path, _target.savePath))
            return err;
        if (Error err = _sys.initGraphics(Runtime::kWidth, Runtime::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
        _cursors.load(_target.path);
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        // Without sound the game plays on silent.
        const bool heard = !audio::startMixerOutput(_sys, mixer);
        _runtime.setMixer(heard ? &mixer : nullptr);
        _sys.setTextInput(true); // a saved game's name is typed
        _runtime.start(kFirstDocument);
        while (!_quit && !_runtime.ended()) {
            handleEvents();
            _runtime.idle();
            for (const std::string &text : _runtime.takeReports())
                log::warning("ishell: %s", text.c_str());
            _sys.updateScreen(_runtime.screen());
            showCursor();
            _sys.delayMillis(1);
        }
        _sys.setTextInput(false);
        _runtime.setMixer(nullptr);
        if (heard)
            _sys.stopAudio();
        return Error::success();
    }

private:
    void present(const Surface &screen) override { _sys.updateScreen(screen); }
    double now() override { return double(_sys.getMillis()); }
    void wait(int milliseconds) override {
        Event event;
        while (_sys.pollEvent(event))
            noticeQuit(event);
        _sys.delayMillis(uint32_t(milliseconds));
    }
    bool leaving() override { return _quit; }

    void noticeQuit(const Event &event) {
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
            _quit = true;
    }

    void handleEvents() {
        Event event;
        while (!_quit && !_runtime.ended() && _sys.pollEvent(event)) {
            noticeQuit(event);
            switch (event.type) {
            case EventType::kKeyDown:
                // Those that type a character come as text.
                if (event.key == key::kEscape || event.key == key::kReturn || event.key == key::kBackspace)
                    _runtime.keyDown(char(event.key));
                break;
            case EventType::kTextInput:
                for (const char *c = event.text; *c; c++)
                    if (uint8_t(*c) >= ' ' && uint8_t(*c) < 0x7f)
                        _runtime.keyDown(*c);
                break;
            case EventType::kMouseMove:
                if (_pressed)
                    _runtime.mouseDragged(event.mouseX, event.mouseY);
                else
                    _runtime.mouseOver(event.mouseX, event.mouseY);
                break;
            case EventType::kMouseDown:
                if (event.button == MouseButton::kLeft && !_pressed) {
                    _pressed = true;
                    _runtime.mouseDown(event.mouseX, event.mouseY);
                }
                break;
            case EventType::kMouseUp:
                if (event.button == MouseButton::kLeft && _pressed) {
                    _pressed = false;
                    _runtime.mouseUp(event.mouseX, event.mouseY);
                    _runtime.mouseOver(event.mouseX, event.mouseY);
                }
                break;
            default:
                break;
            }
        }
    }

    void showCursor() {
        const Cursor *cursor = _cursors.find(_runtime.cursor(), now());
        if (cursor != _shownCursor) {
            _sys.setMouseCursor(cursor);
            _shownCursor = cursor;
        }
        if (_runtime.cursorShown() != _cursorVisible) {
            _cursorVisible = _runtime.cursorShown();
            _sys.setMouseCursorVisible(_cursorVisible);
        }
    }

    System &_sys;
    GameTarget _target;
    Runtime _runtime;
    Cursors _cursors;
    const Cursor *_shownCursor = nullptr;
    bool _cursorVisible = true;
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
        caps.resumeRestriction = "The Crystal Key isn't played yet";
        caps.pauseRestriction = "The Crystal Key isn't played yet";
        caps.fpsRestriction = "The Crystal Key isn't played yet";
        return caps;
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
