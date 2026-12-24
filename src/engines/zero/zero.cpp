// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine, which so far shows an empty
// screen.

#include "engines/engine.h"
#include "engines/zero/swbf/detection.h"

namespace reluva::zero {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class ZeroEngine : public Engine {
public:
    ZeroEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making a ZeroEngine to run one.
 */
class ZeroMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "zero"; }
    const char *name() const override { return "Zero"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return swbf::detectGame(id(), dir);
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> &) const override {
        return gameId == swbf::kGameId ? swbf::missingParts(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return swbf::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return swbf::addToImport(plan, source, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return swbf::verifyGameFiles(gameId, dir);
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == swbf::kGameId ? std::vector<std::string>{"GameData/Battlefront.exe", "LaunchBF.exe"}
                                       : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != swbf::kGameId)
            return title;
        title.name = swbf::kName;
        if (!detectFromTable(id(), swbf::variants(), dir).empty()) {
            title.version = "1.0";
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != swbf::kGameId)
            return {};
        return {{"Install/docs/english/readme.txt", "Readme", ""},
                {"Install/docs/english/trouble.rtf", "Troubleshooting Guide", ""},
                {"Install/docs/english/license.txt", "License", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != swbf::kGameId)
            return caps;
        const std::string unplayable = std::string(swbf::kName) + " can't be played yet.";
        caps.resumeRestriction = unplayable;
        caps.pauseRestriction = unplayable;
        caps.fpsRestriction = unplayable;
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<ZeroEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::zero

namespace reluva {

const MetaEngine &zeroMetaEngine() {
    static const zero::ZeroMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
