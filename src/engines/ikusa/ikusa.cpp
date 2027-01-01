// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa: the engine's MetaEngine (its name, recognising and importing its
// games, making an Engine to run one) and its Engine, which plays the game's own
// program in the x86 emulator
// (docs/engines/ikusa/games/galaxyangel/systems/running.md).

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/ikusa/galaxyangel/host/player.h"
#include "engines/ikusa/galaxyangel/import.h"
#include "engines/ikusa/galaxyangel/release.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva::ikusa {

namespace {

/**
 * Galaxy Angel running: its program played (Player), its frames shown, the
 * player's input passed on, until it ends or the player leaves.
 */
class IkusaEngine : public Engine {
public:
    IkusaEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (!fs::findFile(_target.path, "GA.exe"))
            return Error::fail("Galaxy Angel's program, GA.exe, isn't in " + _target.path.string());
        int resume = 0;
        if (!_target.resumeSave.empty()) {
            const std::vector<SavedGameInfo> saves = galaxyangel::savedGames(_target.savePath);
            if (std::ranges::none_of(saves, [&](const SavedGameInfo &s) { return s.id == _target.resumeSave; }))
                return Error::fail("The saved game to continue isn't there any more, or can't be read");
            resume = std::stoi(_target.resumeSave);
        }
        // Without an audio device nothing is heard; the game still plays.
        audio::Mixer mixer(_sys.audioRate());
        const int volume = settings::volume(_target.settings, settings::kMasterVolume);
        mixer.setMasterVolume(resume ? 0 : volume);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, !audio::startMixerOutput(_sys, mixer)};
        galaxyangel::Player player(_target.path, _target.savePath, _target.settings, audioStop.on ? &mixer : nullptr,
                                   resume);
        return play(player, mixer, volume);
    }

private:
    Error play(galaxyangel::Player &player, audio::Mixer &mixer, int volume) {
        player.start();
        // Losing focus stops the program and its clock, which run on a
        // thread of their own, not only the frames shown.
        struct PauseScope {
            System &sys;
            galaxyangel::Player &player;
            ~PauseScope() {
                sys.setPauseHandshake({});
                player.pause(false);
            }
        } pauseScope{_sys, player};
        _sys.setPauseHandshake([&player](bool suspend) { return player.pause(suspend); });
        _sys.setWindowTitle("Reluva - " + _target.description);
        setSize(640, 480);
        _sys.updateScreen(_screen); // black while it loads
        std::vector<uint32_t> pixels;
        bool resuming = player.isResuming();
        while (true) {
            if (resuming && !player.isResuming()) {
                resuming = false;
                mixer.setMasterVolume(volume);
            }
            GamepadState pad;
            player.gamepad(_sys.readGamepad(pad) ? &pad : nullptr);
            _sys.setMouseCursorVisible(player.showsPointer());
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type != EventType::kQuit && ev.type != EventType::kReturnToLauncher)
                    player.input(ev);
                else if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                    return Error::success();
            }
            int width = 0;
            int height = 0;
            if (player.frame(pixels, width, height))
                show(pixels, width, height);
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            std::string error;
            if (player.finished(error) && !error.empty() && resuming)
                return Error::fail("The saved game couldn't be loaded: " + error);
            if (player.finished(error))
                return error.empty() ? Error::success()
                                     : Error::fail("The game went where Reluva can't follow it yet, and stopped "
                                                   "(what it hadn't saved is lost): " +
                                                   error);
            _sys.delayMillis(5);
        }
    }

    void setSize(int width, int height) {
        log::warnIfFailed(_sys.initGraphics(width, height, PixelFormat::kRGBA32), "no picture");
        _screen.create(width, height, PixelFormat::kRGBA32);
    }

    void show(const std::vector<uint32_t> &pixels, int width, int height) {
        if (width != _screen.w || height != _screen.h)
            setSize(width, height);
        // 0xAARRGGBB to R, G, B, A in memory.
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

    // Whether to leave after the window was closed (or, `toLauncher`, the
    // launcher was asked for): the player is asked, as what the game hasn't
    // saved would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. What the game hasn't saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises and imports, and making an IkusaEngine to run one.
 */
class IkusaMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "ikusa"; }
    const char *name() const override { return "Ikusa"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), galaxyangel::variants(), dir);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == galaxyangel::kId ? std::vector<std::string>{"GA.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != galaxyangel::kId)
            return {};
        return {galaxyangel::kTitle, "", galaxyangel::versionIn(dir), ""};
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == galaxyangel::kId ? galaxyangel::missingContent(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != galaxyangel::kId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, galaxyangel::fileChecks(dir));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return galaxyangel::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return galaxyangel::addToImport(plan, source, message);
    }

    void chooseInImport(ImportPlan &plan, size_t option) const override { galaxyangel::chooseInImport(plan, option); }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return target.gameId == galaxyangel::kId && !target.savePath.empty() ? galaxyangel::savedGames(target.savePath)
                                                                             : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == galaxyangel::kId ? galaxyangel::actions() : std::vector<InputAction>{};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != galaxyangel::kId)
            return caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resume = true;
        caps.manualPause = true;
        caps.fpsRestriction = "The game's own program sets its pace, at up to 60 frames a second.";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<IkusaEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::ikusa

namespace reluva {

const MetaEngine &ikusaMetaEngine() {
    static const ikusa::IkusaMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
