// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// iShell: the engine's MetaEngine (its name, the releases it recognises,
// importing them, making an Engine to run one) and its Engine.

#include "engines/engine.h"
#include "engines/ishell/detection.h"

namespace reluva::ishell {

namespace {

const char *const kGameId = "crystalkey";

/**
 * The game running: for now an empty screen until the player quits.
 */
class IshellEngine : public Engine {
public:
    IshellEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making an IshellEngine to run one.
 */
class IshellMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "ishell"; }
    const char *name() const override { return "iShell"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"The Crystal Key v11.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "The Crystal Key";
        if (!detectFromTable(id(), variants(), dir).empty()) {
            title.version = "1.1";
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"Readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectGame(id(), dir);
        if (!found.empty() && !ishell::missingParts(dir).empty())
            found.front().description += " (without its CDs: import it with them to play)";
        return found;
    }

    std::string missingParts(const std::string &gameId, const std::filesystem::path &dir,
                             const std::map<std::string, std::string> & /*settings*/) const override {
        return gameId == kGameId ? ishell::missingParts(dir) : std::string();
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return ishell::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return ishell::addToImport(id(), plan, file, message);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "The Crystal Key isn't played yet";
        caps.pauseRestriction = "The Crystal Key isn't played yet";
        caps.fpsRestriction = "The Crystal Key isn't played yet";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<IshellEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::ishell

namespace reluva {

const MetaEngine &ishellMetaEngine() {
    static const ishell::IshellMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
