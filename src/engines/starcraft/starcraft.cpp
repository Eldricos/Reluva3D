// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// StarCraft: the engine's MetaEngine (its name, the releases it recognises,
// making an Engine to run one) and its Engine. The game isn't played yet: it
// shows an empty screen.

#include "common/fs.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/starcraft/formats/game_files.h"

namespace reluva::starcraft {

namespace {

const char *const kGameId = "starcraft";
const char *const kProgram = "StarCraft.exe";
const char *const kLibrary = "storm.dll";
const char *const kData = "StarDat.mpq";
const char *const kPatch = "patch_rt.mpq";

// The releases it recognises. StarDat.mpq is only looked for: the installer puts data made from the player's CD key in
// it, so its hash says nothing of the release.
const std::vector<GameVariant> kVariants = {
    {kGameId,
     "StarCraft (English, 1.05)",
     "en",
     "windows",
     {{kProgram, "fc0bfe9279440caae071142a986ec5c1", 1042432},
      {kLibrary, "edd3a87ec229bd60350170fc1a7730a0", 221184},
      {kPatch, "afaa7fc5e3725cab5861766d6f8a6727", 566212},
      {kData, "", -1}}},
};
const std::vector<GameVariant> kFallback = {
    {kGameId, "StarCraft (unknown release)", "", "windows", {{kProgram, "", -1}, {kLibrary, "", -1}, {kData, "", -1}}},
};

/**
 * The game running: for now an empty screen until the player quits.
 */
class StarcraftEngine : public Engine {
public:
    StarcraftEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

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
 * recognises, and making a StarcraftEngine to run one.
 */
class StarcraftMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "starcraft"; }
    const char *name() const override { return "StarCraft"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{kProgram} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != kGameId)
            return title;
        title.name = "StarCraft";
        if (!detectFromTable(id(), kVariants, dir).empty()) {
            title.version = "1.05";
            title.language = "English";
        }
        return title;
    }

    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"patch.txt", "Patch Notes", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        std::vector<DetectedGame> found = detectFromTable(id(), kVariants, dir);
        if (found.empty() && fs::findFile(dir, kProgram) && fs::findFile(dir, kLibrary) && fs::findFile(dir, kData))
            found.push_back({id(), kGameId, "StarCraft (unknown release)", "", "windows"});
        return found;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, gameId, dir);
        for (FileCheck &check : checks)
            if (check.name == kData || check.name == kPatch)
                check.test = [release = check.test](const std::filesystem::path &file) {
                    const std::string fault = release ? release(file) : std::string();
                    return fault.empty() ? archiveFault(file) : fault;
                };
        for (FileCheck &check : filesIn(dir, "maps", {".scm"}, mapFault, true))
            checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resumeRestriction = "StarCraft isn't played yet";
        caps.pauseRestriction = "StarCraft isn't played yet";
        caps.fpsRestriction = "StarCraft isn't played yet";
        return caps;
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StarcraftEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::starcraft

namespace reluva {

const MetaEngine &starcraftMetaEngine() {
    static const starcraft::StarcraftMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
