// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Scooby-Doo: the engine's MetaEngine (its name, recognising and importing
// its games, making an Engine to run one) and its Engine, which so far
// shows an empty screen.

#include "engines/engine.h"
#include "engines/scoobydoo/detection.h"

namespace reluva::scoobydoo {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class ScoobydooEngine : public Engine {
public:
    ScoobydooEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making a ScoobydooEngine to run one.
 */
class ScoobydooMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "scoobydoo"; }
    const char *name() const override { return "Scooby-Doo"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return scoobydoo::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return scoobydoo::addToImport(plan, source, message);
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ScoobydooEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::scoobydoo

namespace reluva {

const MetaEngine &scoobydooMetaEngine() {
    static const scoobydoo::ScoobydooMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
