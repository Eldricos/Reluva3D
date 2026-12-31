// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Director: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine. So far it recognises nothing
// and shows an empty screen.

#include "engines/engine.h"

namespace reluva::director {

namespace {

// The releases it recognises: files that must be there, with the MD5 of
// their start and their size, as `reluva --hash <files...>` prints them.
// A folder matching every file of a variant is that release.
const std::vector<GameVariant> kVariants = {
    // {"<game id>", "<Game name> (<release>)", "en", "windows",
    //  {{"<file>", "<md5>", <size>}, {"<other file>", "", -1}}},
};

/**
 * The game running: for now an empty screen until the player quits.
 */
class DirectorEngine : public Engine {
public:
    DirectorEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making a DirectorEngine to run one.
 */
class DirectorMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "director"; }
    const char *name() const override { return "Director"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectFromTable(id(), kVariants, dir);
    }

    // Before adding a game to kVariants, follow the launcher integration
    // checklist in docs/launcher-integration.md: metadata/<game-id>.ini,
    // iconCandidates, addons/addToImport and titleInfo as applicable.
    // Use the shared System clock and focus-pause policy in gameplay.
    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<DirectorEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::director

namespace reluva {

const MetaEngine &directorMetaEngine() {
    static const director::DirectorMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
