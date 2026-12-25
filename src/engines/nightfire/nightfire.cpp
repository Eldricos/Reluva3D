// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine. Started from the template
// (cmake/NewEngine.cmake): so far it recognises the game and shows an empty
// screen.

#include "common/detection.h"
#include "engines/engine.h"

namespace reluva::nightfire {

namespace {

// Detection keys on the engine, the two game DLLs and the archive. Bond.exe
// is left out: SafeDisc wraps it, so Reluva takes no signature of it, and
// an official patch's launcher may differ from 1.0's.
const std::vector<GameVariant> kVariants = {
    // The English retail release, 1.0 by its readme and by the version
    // engine.dll reports when no patch has left a sierra.inf (0x43057ea0).
    {"nightfire",
     "James Bond 007: Nightfire",
     "en",
     "windows",
     {{"engine.dll", "3a4b749e458ab7be25e2229c323cfe2e", 1273856},
      {"bond/dlls/game.dll", "37935962d917807a817bf4b92e231b8c", 1560576},
      {"bond/cl_dlls/client.dll", "48ac138394fdf7fb26b135cc2924605e", 708608},
      {"bond/assets.007", "dcde817196271f1afeb8f282e3eec64e", 484612793}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches. It can't run without any of the
// four; bond/assets.007, the game's own archive, is what keeps another
// game with an engine.dll from being taken for it.
const std::vector<GameVariant> kFallback = {
    {"nightfire",
     "James Bond 007: Nightfire (unknown release)",
     "",
     "windows",
     {{"engine.dll", "", -1},
      {"bond/dlls/game.dll", "", -1},
      {"bond/cl_dlls/client.dll", "", -1},
      {"bond/assets.007", "", -1}}},
};

/**
 * The game running: for now an empty screen until the player quits.
 */
class NightfireEngine : public Engine {
public:
    NightfireEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making a NightfireEngine to run one.
 */
class NightfireMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "nightfire"; }
    const char *name() const override { return "James Bond 007: Nightfire"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        auto found = detectFromTable(id(), kVariants, dir);
        if (found.empty())
            found = detectFromTable(id(), kFallback, dir);
        return found;
    }

    // Use the shared System clock and focus-pause policy in gameplay.
    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NightfireEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::nightfire

namespace reluva {

const MetaEngine &nightfireMetaEngine() {
    static const nightfire::NightfireMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
