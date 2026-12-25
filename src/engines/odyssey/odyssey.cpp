// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Odyssey: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine. Started from the template
// (cmake/NewEngine.cmake): so far it recognises Knights of the Old Republic
// and imports it, but shows an empty screen.

#include "engines/engine.h"
#include "engines/odyssey/kotor/detection.h"
#include "engines/odyssey/kotor/import.h"

namespace reluva::odyssey {

namespace {

/**
 * The game running: for now an empty screen until the player quits.
 */
class OdysseyEngine : public Engine {
public:
    OdysseyEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making an OdysseyEngine to run one.
 */
class OdysseyMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "odyssey"; }
    const char *name() const override { return "Odyssey"; }
    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return kotor::detect(id(), dir);
    }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return kotor::planImport(source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return kotor::addToImport(plan, file, message);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId == kotor::kGameId)
            return kotor::verifyGameFiles(dir);
        return MetaEngine::verifyGameFiles(gameId, dir);
    }

    // The version the release Reluva knows says it is, in its readme
    // (ReadMe-KotOR.txt, "Version 1.0").
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kotor::kGameId)
            return {};
        return {kotor::kName, "", kotor::knownRelease(dir) ? "1.0" : "", ""};
    }

    // The 1.03 patch can't be added yet: no copy of it is to hand to check
    // what it does. The game has no expansion.
    GameAddons addons(const std::string & /*gameId*/, const std::filesystem::path & /*dir*/) const override {
        return {AddonStatus::kUnsupported, AddonStatus::kUnsupported};
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId != kotor::kGameId)
            return {};
        return {"swkotor.exe"};
    }

    // What setup installs in docs/ (the CDs' cabinet, formats/files.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kotor::kGameId)
            return {};
        return {{"docs/KotOR Manual.pdf", "Manual (PDF)", ""},
                {"docs/ReadMe-KotOR.txt", "Readme", ""},
                {"docs/KotOR Troubleshooting.rtf", "Troubleshooting Guide", ""}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string & /*gameId*/) const override {
        GameplayCapabilities caps;
        caps.resumeRestriction = "The game can't be played in Reluva yet: it shows an empty screen.";
        caps.pauseRestriction = caps.resumeRestriction;
        caps.fpsRestriction = caps.resumeRestriction;
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<OdysseyEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::odyssey

namespace reluva {

const MetaEngine &odysseyMetaEngine() {
    static const odyssey::OdysseyMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
