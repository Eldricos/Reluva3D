// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hasbro Classic Games: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine,
// which so far shows an empty screen
// (docs/engines/hasbroclassic/games/classiccard/PLAN.md).

#include "engines/engine.h"
#include "engines/hasbroclassic/detection.h"

namespace reluva::hasbroclassic {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class HasbroClassicEngine : public Engine {
public:
    HasbroClassicEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making a HasbroClassicEngine to run one.
 */
class HasbroClassicMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "hasbroclassic"; }
    const char *name() const override { return "Hasbro Classic Games"; }

    // The board games' collection is to join the cards'.
    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kClassicCardId ? std::vector<std::string>{"ClassicCard.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kClassicCardId)
            return title;
        title.name = "Parker Brothers Classic Card Games";
        if (const auto found = detectGame(id(), dir); !found.empty() && found[0].language == "en")
            title.language = "English";
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kClassicCardId)
            return {};
        return {{"ReadmeCard.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kClassicCardId ? hasbroclassic::missingContent(dir) : std::string();
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kClassicCardId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return hasbroclassic::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return hasbroclassic::addToImport(plan, source, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kClassicCardId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "Parker Brothers Classic Card Games isn't played yet";
        caps.pauseRestriction = "Parker Brothers Classic Card Games isn't played yet";
        caps.fpsRestriction = "Parker Brothers Classic Card Games isn't played yet";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<HasbroClassicEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::hasbroclassic

namespace reluva {

const MetaEngine &hasbroclassicMetaEngine() {
    static const hasbroclassic::HasbroClassicMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
