// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LEGO Chess: the engine's MetaEngine (what the launcher asks of the game,
// making an Engine to run it) and its Engine, so far an empty screen.

#include "engines/engine.h"
#include "engines/legochess/detection.h"

namespace reluva::legochess {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class LegochessEngine : public Engine {
public:
    LegochessEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * The engine as the launcher sees it: its name, the game it recognises and
 * imports, and making a LegochessEngine to run it.
 */
class LegochessMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "legochess"; }
    const char *name() const override { return "LEGO Chess"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"Lego Chess.exe"} : std::vector<std::string>{};
    }

    // Its window's title is "LEGO Chess V 2.05" (0x477464, the number at
    // 0x407477); its version resource says 1.0.0.1.
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        return {"LEGO Chess", "", knownRelease(dir) ? "2.05" : "", ""};
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? legochess::missingParts(dir) : std::string();
    }

    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? legochess::missingContent(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return legochess::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return legochess::addToImport(id(), plan, file, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyFiles(dir, gameFileChecks(dir));
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.resumeRestriction = "LEGO Chess isn't played yet";
        caps.pauseRestriction = "LEGO Chess isn't played yet";
        caps.fpsRestriction = "LEGO Chess isn't played yet";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<LegochessEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::legochess

namespace reluva {

const MetaEngine &legochessMetaEngine() {
    static const legochess::LegochessMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
