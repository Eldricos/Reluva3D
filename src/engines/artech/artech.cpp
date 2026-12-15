// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Artech: the engine's MetaEngine (its name, recognising and importing its
// games, making an Engine to run one) and its Engine, which so far shows an
// empty screen (docs/engines/artech/games/wof2003/PLAN.md).

#include "engines/artech/detection.h"
#include "engines/engine.h"

namespace reluva::artech {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class ArtechEngine : public Engine {
public:
    ArtechEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        if (Error err = _sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8))
            return err;
        _sys.setWindowTitle(("Reluva - " + _target.description).c_str());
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
 * recognises, and making a ArtechEngine to run one.
 */
class ArtechMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "artech"; }
    const char *name() const override { return "Artech"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return artech::planImport(id(), source);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ArtechEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::artech

namespace reluva {

const MetaEngine &artechMetaEngine() {
    static const artech::ArtechMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
