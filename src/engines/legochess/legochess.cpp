// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess: the engine's MetaEngine (what the launcher asks of the game,
// making an Engine to run it) and its Engine, which plays the game's own
// program in the x86 emulator (docs/engines/legochess/systems/running.md).

#include "audio/general_midi.h"
#include "audio/mixer.h"
#include "audio/sample_synth.h"
#include "common/net.h"
#include "common/settings.h"
#include "common/stream.h"
#include "engines/engine.h"
#include "engines/legochess/controls.h"
#include "engines/legochess/detection.h"
#include "engines/legochess/host/player.h"
#include "engines/legochess/play_settings.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>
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
        Player player(_target.path, _target.savePath, settings, mixer, instruments());
        player.network = network();
        player.start();
        // The program runs on a thread of its own, its clock with it: a
        // pause has to hold it too, not only the frames shown.
        struct PauseScope {
            System &sys;
            ~PauseScope() {
                sys.setFocusPauseAllowed(true);
                sys.setPauseHandshake({});
            }
        } pauseScope{_sys};
        Controls controls(_target.settings);
        controls.send = [&player](const Event &event) { player.input(event); };
        _sys.setPauseHandshake([&](bool suspend) {
            if (suspend)
                controls.release();
            return player.pause(suspend);
        });
        std::vector<uint32_t> pixels;
        bool pointer = true;
        bool inNetworkGame = false;
        while (true) {
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                controls.event(ev, player.typing());
            }
            for (int i = 0; i < 2; ++i) {
                GamepadState pad;
                controls.controller(i, _sys.readGamepad(i, pad) ? &pad : nullptr);
            }
            controls.update(player.typing(), _sys.getMillis(), width);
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
            if (const bool networked = player.inNetworkGame(); networked != inNetworkGame) {
                inNetworkGame = networked;
                _sys.setFocusPauseAllowed(!networked);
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

    // Network games over the machine's network: those open are looked for
    // on the local networks and this machine, and where the game's own
    // "Join" asks the player for an address, there.
    x86::DirectPlay::Network network() {
        x86::DirectPlay::Network n;
        n.open = [this](uint16_t port) {
            std::unique_ptr<net::UdpSocket> socket;
            return _sys.openUdp(port, socket) ? nullptr : std::move(socket);
        };
        n.resolve = [this](const std::string &host, uint32_t &ip) { return _sys.resolveHost(host, ip); };
        n.search.push_back(net::Address::broadcast(x86::kDirectPlayPort));
        for (const uint32_t ip : _sys.broadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({0x7f000001, x86::kDirectPlayPort});
        return n;
    }

    // What the music plays on: the player's own sound font or DLS file, or
    // null for Reluva's instruments, which play too if it can't be used.
    std::shared_ptr<const audio::MidiInstruments> instruments() {
        const auto file = _target.settings.find(settings::kMidiInstruments);
        if (file == _target.settings.end() || file->second.empty())
            return nullptr;
        std::vector<uint8_t> data;
        audio::DlsCollection collection;
        Error e =
            readFile(file->second, data) ? audio::readInstruments(data, collection) : Error::fail("it can't be read.");
        if (e) {
            _sys.showError("Music Instruments", file->second +
                                                    " isn't a sound font or DLS file Reluva can use: " + e.message +
                                                    "\n\nThe music plays on Reluva's own instruments instead.");
            return nullptr;
        }
        return audio::dlsInstruments(std::move(collection));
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
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly; // its Settings have none for keys
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.manualPause = true;
        // All its command line knows is /video (0x409cc2).
        caps.resumeRestriction = "The game loads its saves only from its own menus, not as it starts.";
        caps.fpsRestriction = "The game's own program sets its pace; a shared frame cap hasn't been tested with it.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return gameId == kGameId ? actions() : std::vector<InputAction>{};
    }

    // The original's configuration program's choices that matter here, the
    // first of each the default; and what the music plays on.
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
        GameOption instruments;
        instruments.key = settings::kMidiInstruments;
        instruments.label = "Music Instruments";
        instruments.tooltip = "A sound font (.sf2) or DLS file of your own for the music to play on. Left empty, "
                              "Reluva's own instruments.";
        instruments.text = true;
        instruments.fileTypes = "sf2;dls";
        return {renderer, resolution, instruments};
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
