// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph: the engine's MetaEngine (its name, the games it recognises
// and imports, making an Engine to run one) and its Engine, which runs the
// game's own program (host/player.h).

#include "audio/mixer.h"
#include "common/settings.h"
#include "engines/engine.h"
#include "engines/terraglyph/detection.h"
#include "engines/terraglyph/host/player.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace reluva::terraglyph {

namespace {

/**
 * The game running: its program played (Player), its picture shown and
 * the player's input passed on, until it exits or the player leaves.
 */
class TerraglyphEngine : public Engine {
public:
    TerraglyphEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        // Without an audio device nothing is heard; the game still plays.
        _mixer = std::make_unique<audio::Mixer>(_sys.audioRate());
        _mixer->setMasterVolume(settings::volume(_target.settings, settings::kMasterVolume));
        _audioOut = !audio::startMixerOutput(_sys, *_mixer);
        struct AudioStop {
            System &sys;
            bool on;
            ~AudioStop() {
                if (on)
                    sys.stopAudio();
            }
        } audioStop{_sys, _audioOut};
        if (Error err = _sys.initGraphics(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32))
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        return play();
    }

private:
    Error play() {
        Player player(_target.path, _target.savePath, _audioOut ? _mixer.get() : nullptr);
        player.start();
        // The launcher's pause holds the program too: its own threads would
        // otherwise go on, its films and sound with them. Cleared before the
        // player goes.
        _sys.setPauseHandshake([&player](bool suspend) {
            if (suspend)
                return player.suspend(std::chrono::milliseconds(500));
            player.resume();
            return true;
        });
        struct HandshakeClear {
            System &sys;
            ~HandshakeClear() { sys.setPauseHandshake({}); }
        } handshakeClear{_sys};
        Surface screen;
        screen.create(Player::kWidth, Player::kHeight, PixelFormat::kRGBA32);
        _sys.updateScreen(screen); // black while it loads
        std::vector<uint32_t> pixels;
        bool pointerShown = true;
        while (true) {
            if (const bool shown = player.cursorShown(); shown != pointerShown) {
                pointerShown = shown;
                _sys.setMouseCursorVisible(shown);
            }
            Event ev;
            while (_sys.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (confirmQuit(ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                player.input(ev);
            }
            if (player.frame(pixels)) {
                for (int y = 0; y < Player::kHeight; ++y) {
                    uint8_t *row = screen.row(y);
                    for (int x = 0; x < Player::kWidth; ++x, row += 4) {
                        const uint32_t v = pixels[size_t(y) * Player::kWidth + size_t(x)];
                        row[0] = uint8_t(v >> 16);
                        row[1] = uint8_t(v >> 8);
                        row[2] = uint8_t(v);
                        row[3] = 255;
                    }
                }
                _sys.updateScreen(screen);
            }
            bool ended = false;
            std::string error;
            if (player.finished(ended, error)) {
                if (error.empty())
                    return Error::success();
                return Error::fail(ended ? error
                                         : "The game went where Reluva can't follow it yet, and stopped: " + error);
            }
            _sys.delayMillis(5);
        }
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
    std::unique_ptr<audio::Mixer> _mixer;
    bool _audioOut = false;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a TerraglyphEngine to run one.
 */
class TerraglyphMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "terraglyph"; }
    const char *name() const override { return "TerraGlyph"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return terraglyph::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return terraglyph::addToImport(plan, source, message);
    }

    // Before adding a game to kVariants, follow the launcher integration
    // checklist in docs/launcher-integration.md: metadata/<game-id>.ini,
    // iconCandidates, addons/addToImport and titleInfo as applicable.
    // Use the shared System clock and focus-pause policy in gameplay.
    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TerraglyphEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::terraglyph

namespace reluva {

const MetaEngine &terraglyphMetaEngine() {
    static const terraglyph::TerraglyphMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
