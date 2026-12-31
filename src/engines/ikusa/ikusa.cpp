// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Ikusa: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine. So far it recognises nothing
// and shows an empty screen.

#include "engines/engine.h"

namespace reluva::ikusa {

namespace {

// The releases it recognises, none yet: files that must be there, with the
// MD5 of their start and their size, as `reluva --hash <files...>` prints
// them. A folder matching every file of a variant is that release.
const std::vector<GameVariant> kVariants = {};

/**
 * The game running: for now an empty screen until the player quits.
 */
class IkusaEngine : public Engine {
public:
    IkusaEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making an IkusaEngine to run one.
 */
class IkusaMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "ikusa"; }
    const char *name() const override { return "Ikusa"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), kVariants, dir);
    }

    // Before adding a game to kVariants, follow the launcher integration
    // checklist in docs/launcher-integration.md: metadata/<game-id>.ini,
    // iconCandidates, addons/addToImport and titleInfo as applicable.
    // Use the shared System clock and focus-pause policy in gameplay.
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
