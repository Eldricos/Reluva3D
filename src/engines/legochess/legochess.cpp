// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess: the engine's MetaEngine (what the launcher asks of the game,
// making an Engine to run it) and its Engine, which plays the game's own
// program in the x86 emulator (docs/engines/legochess/systems/running.md).

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/legochess/detection.h"
#include "engines/legochess/host/player.h"
#include "engines/legochess/play_settings.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reluva::legochess {

namespace {

/**
 * The game running: its program played (Player), its frames shown and the
 * player's input passed on, until it ends or the player leaves.
 */
class LegochessEngine : public Engine {
public:
    LegochessEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (const std::string missing = missingParts(_target.path); !missing.empty())
            return Error::fail(missing);
        // Without an audio device nothing is heard; the game still plays.
        audio::Mixer mixer(_sys.audioRate());
        mixer.setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, mixer);
        const Error e = play(audioOut ? &mixer : nullptr);
        if (audioOut)
            _sys.stopAudio();
        return e;
    }

private:
    Error play(audio::Mixer *mixer) {
        const PlaySettings settings = playSettings(_target.settings);
        int width = settings.width;
        int height = settings.height;
        if (Error e = screen(width, height))
            return e;
        _sys.setWindowTitle("Reluva - " + _target.description);
        Player player(_target.path, _target.savePath, settings, mixer);
        player.start();
        // The program runs on a thread of its own, its clock with it: a
        // pause has to hold it too, not only the frames shown.
        struct PauseScope {
            System &sys;
            ~PauseScope() { sys.setPauseHandshake({}); }
        } pauseScope{_sys};
        _sys.setPauseHandshake([&player](bool suspend) { return player.pause(suspend); });
        std::vector<uint32_t> pixels;
        bool pointer = true;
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
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h)) {
                if (w != width || h != height) {
                    width = w;
                    height = h;
                    if (Error e = screen(width, height))
                        return e;
                }
                show(pixels);
                if (const bool shown = player.pointerShown(); shown != pointer) {
                    pointer = shown;
                    _sys.setMouseCursorVisible(shown);
                }
            }
            if (const std::string out = player.takeOutput(); !out.empty())
                std::fputs(out.c_str(), stderr);
            std::string error;
            if (player.finished(error))
                return error.empty() ? Error::success()
                                     : Error::fail("The game stopped, and what it hadn't saved is lost: " + error);
            _sys.delayMillis(2);
        }
    }

    Error screen(int width, int height) {
        if (Error e = _sys.initGraphics(width, height, PixelFormat::kRGBA32))
            return e;
        _screen.create(width, height, PixelFormat::kRGBA32);
        _sys.updateScreen(_screen); // black until the first frame
        return Error::success();
    }

    // 0xAARRGGBB to R, G, B, A in memory.
    void show(const std::vector<uint32_t> &pixels) {
        size_t at = 0;
        for (int y = 0; y < _screen.h; ++y) {
            uint8_t *row = _screen.row(y);
            for (int x = 0; x < _screen.w; ++x, row += 4) {
                const uint32_t v = pixels[at++];
                row[0] = uint8_t(v >> 16);
                row[1] = uint8_t(v >> 8);
                row[2] = uint8_t(v);
                row[3] = 255;
            }
        }
        _sys.updateScreen(_screen);
    }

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
 * The engine as the launcher sees it: its name, the game it recognises and
 * imports, and making a LegochessEngine to run it.
 */
class LegochessMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "legochess"; }
    const char *name() const override { return "LEGO Chess"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"Lego Chess.exe"} : std::vector<std::string>{};
    }

    // Its window's title is "LEGO Chess V 2.05" (0x477464, the number at
    // 0x407477); its version resource says 1.0.0.1.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {"LEGO Chess", "", knownRelease(dir) ? "2.05" : "", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? legochess::missingParts(dir) : std::string();
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? legochess::missingContent(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return legochess::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return legochess::addToImport(id(), plan, file, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "The game keeps its own saved games, by player, and loads them itself.";
        caps.pauseRestriction = "Pausing with Pause/Break hasn't been checked with the game yet; losing focus "
                                "pauses it.";
        caps.fpsRestriction = "The game sets its own pace.";
        return caps;
    }

    // The original's configuration program's choices that matter here. The
    // first of each is the default.
    std::vector<GameOption> engineOptions() const override {
        GameOption renderer;
        renderer.key = "renderer";
        renderer.label = "Renderer";
        renderer.tooltip = "The original's three ways of drawing. DirectX and Glide, for 3D cards, smooth the "
                           "textures; Software doesn't. DirectX is the fastest here.";
        renderer.choices = {{"directx", "DirectX"}, {"glide", "3dfx Glide"}, {"software", "Software"}};
        GameOption resolution;
        resolution.key = "resolution";
        resolution.label = "Resolution";
        resolution.tooltip = "The size the game draws at. 3dfx Glide goes no higher than 800x600.";
        resolution.choices = {{"640x480", "640x480"}, {"800x600", "800x600"}, {"1024x768", "1024x768"}};
        return {renderer, resolution};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<LegochessEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::legochess

namespace reluva {

const MetaEngine &legochessMetaEngine() {
    static const legochess::LegochessMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
