// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Battleship: Surface Thunder: the engine's MetaEngine (its name, the
// releases it recognises, importing the game, making an Engine to run one)
// and its Engine, which plays the game's own program in the x86 emulator.

#include "engines/engine.h"
#include "engines/surfacethunder/detection.h"
#include "engines/surfacethunder/host/player.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/settings.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace reluva::surfacethunder {

namespace {

/**
 * The game running: its own program, in the x86 emulator
 * (docs/engines/surfacethunder/systems/running.md), its frames shown in
 * the window and the player's input passed to it, until it exits or the
 * player leaves.
 */
class SurfacethunderEngine : public Engine {
public:
    SurfacethunderEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (!fs::findFile(_target.path, "Battleship2.exe"))
            return Error::fail("The game's program, Battleship2.exe, isn't in " + _target.path.string());
        // Without an audio device nothing plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        const bool audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, audioOut};
        Player player(_target.path, _target.savePath, audioOut ? _mixer.get() : nullptr, network());
        // The controllers, unless `joystick` is off (reluva.ini): the
        // game's joysticks, which it looks for as it starts.
        const auto joystick = _target.settings.find("joystick");
        _pads = joystick == _target.settings.end() || joystick->second != "off";
        pollPads(player);
        player.start();
        return play(player);
    }

private:
    // Network play over the machine's network: sessions looked for on the
    // local networks, on this machine, and at the host typed in the game's
    // own TCP/IP screen.
    x86::DirectPlay::Network network() {
        x86::DirectPlay::Network n;
        n.open = [this](uint16_t port) {
            std::unique_ptr<net::UdpSocket> socket;
            return _sys.openUdp(port, socket) ? nullptr : std::move(socket);
        };
        n.search.push_back(net::Address::broadcast(x86::kDirectPlayPort));
        for (uint32_t ip : _sys.broadcastAddresses())
            n.search.push_back({ip, x86::kDirectPlayPort});
        n.search.push_back({0x7f000001, x86::kDirectPlayPort});
        n.resolve = [this](const std::string &host, uint32_t &ip) { return _sys.resolveHost(host, ip); };
        return n;
    }

    void pollPads(Player &player) {
        GamepadState pad;
        for (int i = 0; i < x86::Joysticks::kConnectable; ++i)
            player.gamepad(i, _pads && _sys.readGamepad(i, pad) ? &pad : nullptr);
    }

    Error play(Player &player) {
        int width = 640;
        int height = 480;
        auto screen = [&] {
            _sys.initGraphics(width, height, PixelFormat::kRGBA32);
            _screen.create(width, height, PixelFormat::kRGBA32);
        };
        screen();
        _sys.updateScreen(_screen); // black while it loads
        _sys.setWindowTitle("Reluva - " + _target.description);
        bool pointer = true;
        std::vector<uint32_t> pixels;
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
            pollPads(player);
            int w = 0;
            int h = 0;
            if (player.frame(pixels, w, h)) {
                if (w != width || h != height) {
                    width = w;
                    height = h;
                    screen();
                }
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
            if (const bool shown = player.pointerShown(); shown != pointer) {
                pointer = shown;
                _sys.setMouseCursorVisible(shown);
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
    // Ctrl+F5 was pressed): a game in progress would be lost.
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description +
                                    " is still running. A game in progress that hasn't been saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
    Surface _screen;
    std::unique_ptr<audio::Mixer> _mixer;
    bool _pads = true; // the controllers offered to the game
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a SurfacethunderEngine to run one.
 */
class SurfacethunderMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "surfacethunder"; }
    const char *name() const override { return "Battleship: Surface Thunder"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        const std::vector<GamePart> parts = findGameParts(source);
        if (parts.empty())
            return {};
        ImportPlan plan;
        plan.game = DetectedGame{id(), kGameId, "Battleship: Surface Thunder", "en", "windows"};
        for (const GamePart &part : parts) {
            addPartToImport(plan, part);
            // Which release, from an install's files where there is one.
            if (part.kind == GamePart::kInstall)
                if (const std::vector<DetectedGame> found = detectGame(id(), part.dir); !found.empty())
                    plan.game = found[0];
        }
        noteImport(plan);
        plan.addPatchLabel.clear();
        plan.addFolderLabel = "Add CD or installed game...";
        plan.addFolderTooltip = "Copy the game's CD too (or a copy of it), or the game as its setup left it";
        return {plan};
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        const std::vector<GamePart> parts = findGameParts(file);
        if (parts.empty()) {
            message = "not Battleship: Surface Thunder's CD, nor the game as its setup left it";
            return false;
        }
        const size_t before = plan.files.size();
        for (const GamePart &part : parts)
            addPartToImport(plan, part);
        if (plan.files.size() == before) {
            message = "its files are being copied already";
            return false;
        }
        noteImport(plan);
        return true;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<SurfacethunderEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::surfacethunder

namespace reluva {

const MetaEngine &surfacethunderMetaEngine() {
    static const surfacethunder::SurfacethunderMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
