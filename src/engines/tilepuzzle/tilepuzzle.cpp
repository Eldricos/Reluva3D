// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tile Puzzle: an engine of Reluva's own for new games, not one worked out
// from an old one. Its MetaEngine takes any folder with a list of levels
// for a game; its Engine runs the screens.

#include "common/settings.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/tilepuzzle/game/world.h"
#include "engines/tilepuzzle/ui/menus.h"

#include <algorithm>

namespace reluva::tilepuzzle {

namespace {

constexpr const char *kGameId = "tilepuzzle";
constexpr const char *kName = "Tile Puzzle";
// After a long wait (a window being dragged), the game doesn't rush to catch up.
constexpr uint64_t kMostTicks = 8;

/** The game running: its screens, one over the other. */
class TilePuzzleEngine : public Engine {
public:
    TilePuzzleEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        Pack pack;
        if (Error err = Pack::load(_target.path, pack))
            return err;
        Art art;
        std::error_code ec;
        const std::filesystem::path tiles = _target.path / kTilesFile;
        if (std::filesystem::exists(tiles, ec))
            if (Error err = art.loadSheet(tiles))
                return err;
        Sounds sounds(_sys, settings::volume(_target.settings, settings::kMasterVolume));
        Context ctx{std::move(pack), std::move(art), Progress(_target.savePath), sounds, _sys, {}, 0};
        _sys.setWindowTitle("Reluva - " + ctx.pack.title);
        _screens.push_back(makeTitleScreen());
        _screens.back()->shown(ctx);

        Controls controls(_target.settings);
        uint64_t last = clock();
        while (!_screens.empty()) {
            controls.beginFrame();
            bool changed = false;
            bool touched = false;
            Event ev;
            while (!_screens.empty() && _sys.pollEvent(ev)) {
                touched = true;
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher) {
                    if (mayLeave(ctx, ev.type == EventType::kReturnToLauncher))
                        return Error::success();
                    continue;
                }
                controls.event(ev);
                _screens.back()->event(ctx, ev);
                changed |= change(ctx);
            }
            const uint64_t now = clock();
            const int ticks = int(std::min(now - last, kMostTicks));
            last = now;
            // Between two ticks, nothing moves unless there's an event.
            if (ticks == 0 && !touched) {
                _sys.delayMillis(1);
                continue;
            }
            controls.endFrame(_sys, ticks);
            if (_screens.empty())
                break;
            // The key that closed a screen isn't meant for the one behind it.
            if (!changed)
                _screens.back()->update(ctx, controls, ticks);
            change(ctx);
            if (_screens.empty())
                break;
            if (Error err = show(ctx))
                return err;
            _sys.delayMillis(1);
        }
        return Error::success();
    }

private:
    uint64_t clock() const { return _sys.getMillis() * uint64_t(kTicksPerSecond) / 1000; }

    // Takes away and adds the screens asked for, if any.
    bool change(Context &ctx) {
        if (ctx.popped == 0 && ctx.pushed.empty())
            return false;
        for (; ctx.popped > 0; --ctx.popped)
            _screens.pop_back();
        for (auto &screen : std::exchange(ctx.pushed, {}))
            _screens.push_back(std::move(screen));
        if (!_screens.empty())
            _screens.back()->shown(ctx);
        return true;
    }

    bool mayLeave(const Context &ctx, bool toLauncher) {
        const bool unsaved =
            std::any_of(_screens.begin(), _screens.end(), [&ctx](const auto &screen) { return screen->unsaved(ctx); });
        return !unsaved || _sys.confirmQuit("Some levels aren't saved. Leave without saving them?", toLauncher);
    }

    Error show(const Context &ctx) {
        const Screen &screen = *_screens.back();
        if (screen.width() != _surface.w || screen.height() != _surface.h) {
            if (Error err = _sys.initGraphics(screen.width(), screen.height(), PixelFormat::kCLUT8))
                return err;
            _surface.create(screen.width(), screen.height(), PixelFormat::kCLUT8);
            _sys.setPalette(palette().data(), 0, int(palette().size()));
        }
        screen.draw(ctx, _surface);
        _sys.updateScreen(_surface);
        return Error::success();
    }

    System &_sys;
    GameTarget _target;
    Surface _surface;
    std::vector<std::unique_ptr<Screen>> _screens;
};

/** The engine as the launcher sees it: each folder with a game made for it is a game of its own. */
class TilePuzzleMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "tilepuzzle"; }
    const char *name() const override { return kName; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        const std::string title = Pack::readTitle(dir);
        if (title.empty())
            return {};
        return {{id(), kGameId, title, "", ""}};
    }

    Error verifyGameFiles(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        Pack pack;
        if (Error err = Pack::load(dir, pack))
            return err;
        std::error_code ec;
        Art art;
        return std::filesystem::exists(dir / kTilesFile, ec) ? art.loadSheet(dir / kTilesFile) : Error::success();
    }

    GameTitleInfo titleInfo(const std::string & /*gameId*/, const std::filesystem::path &dir) const override {
        const std::string title = Pack::readTitle(dir);
        return {title.empty() ? kName : title, "", "", ""};
    }

    std::vector<std::string> iconCandidates(const std::string & /*gameId*/) const override { return {"icon.png"}; }

    std::string newGameNote() const override {
        return "A new game has one empty level. Start it and choose Level Editor to build it; F1 there shows the keys.";
    }
    Error makeNewGame(const std::filesystem::path &dir, const std::string &title) const override {
        return createPack(dir, title);
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.actionBindings = true;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.manualPause = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        // The game goes by its own ticks, however many frames are drawn.
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 360;
        caps.resumeRestriction = "Levels are short and start afresh; the ones you've beaten are remembered.";
        return caps;
    }

    std::vector<InputAction> inputActions(const std::string & /*gameId*/) const override { return gameActions(); }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<TilePuzzleEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::tilepuzzle

namespace reluva {

const MetaEngine &tilepuzzleMetaEngine() {
    static const tilepuzzle::TilePuzzleMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
