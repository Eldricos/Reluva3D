// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TerraGlyph: the engine's MetaEngine (its name, the games it recognises
// and imports, making an Engine to run one) and its Engine, which so far
// shows an empty screen.

#include "engines/engine.h"
#include "engines/terraglyph/detection.h"

namespace reluva::terraglyph {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class TerraglyphEngine : public Engine {
public:
    TerraglyphEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8))
            return err;
        Surface screen;
        screen.create(kWidth, kHeight, PixelFormat::kCLUT8);
        for (bool running = true; running;) {
            Event ev;
            while (_sys.pollEvent(ev))
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher ||
                    (ev.type == EventType::kKeyDown && ev.key == key::kEscape))
                    running = false;
            _sys.updateScreen(screen);
            _sys.delayMillis(1);
        }
        return Error::success();
    }

private:
    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;
    System &_sys;
    GameTarget _target;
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
