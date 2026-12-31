// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// James Bond 007: Nightfire: the engine's MetaEngine (its name, the releases it recognises,
// what the launcher's library shows and checks of them, importing them, making
// an Engine to run one) and its Engine. Started from the template
// (cmake/NewEngine.cmake): so far it recognises and imports the game, and
// shows an empty screen.

#include "common/detection.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/nightfire/formats/assets.h"
#include "engines/nightfire/host/game_host.h"
#include "engines/nightfire/import.h"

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

// Why Continue Game, manual pause and a frame cap aren't offered.
const char *const kNotRunYet = "Reluva doesn't run the game's own program yet.";

/**
 * The game running: for now an empty screen until the player quits, once
 * the player has entered their CD key, which the game needs to start, as
 * the original does (docs/engines/nightfire/PLAN.md, Decisions).
 */
class NightfireEngine : public Engine {
public:
    NightfireEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const auto key = _target.settings.find(kCdKeySetting);
        if (key == _target.settings.end() || !usableCdKey(key->second))
            return Error::fail(kNoCdKey);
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
 * recognises and imports, their name, icon, files, documents and
 * capabilities in the library, and making a NightfireEngine to run one.
 */
class NightfireMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "nightfire"; }
    const char *name() const override { return "James Bond 007: Nightfire"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override {
        return detectRelease(folderLookup(dir));
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        if (gameId != "nightfire")
            return title;
        title.name = name();
        // Only kVariants' release is known; an unknown one's version and language aren't.
        if (!detectFromTable(id(), kVariants, dir).empty()) {
            title.version = "1.0";
            title.language = "English";
        }
        return title;
    }

    // The installed game or CD 1, and CD 2's mission movies for a plan
    // without them (import.h).
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return nightfire::planImport(*this, source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message) const override {
        return nightfire::addToImport(*this, plan, source, message);
    }

    // The movies are cut scenes, so the game is added without them; whether
    // it plays on without them isn't known (UNCONFIRMED.md).
    std::string missingContent(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == "nightfire" ? missingMovies(dir) : std::string();
    }

    // The readme the setup puts in EA Support, where the import keeps it.
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "nightfire")
            return {};
        return {{"EA Support/readme.txt", "Readme", ""}};
    }

    // Bond.exe's icon is in its resources, which SafeDisc leaves plain;
    // engine.dll's serves a copy without Bond.exe, which detection allows.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == "nightfire" ? std::vector<std::string>{"Bond.exe", "engine.dll"} : std::vector<std::string>{};
    }

    // The files detection knows the release by: a missing one is named; one
    // that isn't 1.0's makes the copy an unknown release, whose files are
    // checked by name alone. Then every file in the archive is read and
    // inflated, in any release: its layout is the engine's, not the release's.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        auto checks = releaseChecks(kVariants, kFallback, gameId, dir);
        if (gameId == "nightfire")
            checks.push_back({"bond/assets.007", archiveTest<AssetsArchive>()});
        return verifyFiles(dir, checks);
    }

    // The player's own CD key, entered once for every game (PLAN.md,
    // Decisions): kept in Reluva's settings, never shown or logged.
    std::vector<GameOption> engineOptions() const override {
        GameOption key{kCdKeySetting,
                       "CD Key",
                       "Your own copy's CD key, as on its case or manual, which the game needs to start, single "
                       "player too, as the original does. It's kept in Reluva's settings and never shown",
                       true,
                       {}};
        key.text = true;
        key.secret = true;
        return {key};
    }

    // nativeControls stays kUnreviewed until the game runs and its own key
    // settings have been looked at.
    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != "nightfire")
            return caps;
        caps.resumeRestriction = kNotRunYet;
        caps.pauseRestriction = kNotRunYet;
        caps.fpsRestriction = kNotRunYet;
        return caps;
    }

    // Use the shared System clock and focus-pause policy in gameplay.
    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<NightfireEngine>(system, target);
    }
};

} // namespace

std::vector<DetectedGame> detectRelease(const FileLookup &files) {
    auto found = detectFromTable("nightfire", kVariants, files);
    if (found.empty())
        found = detectFromTable("nightfire", kFallback, files);
    return found;
}

} // namespace reluva::nightfire

namespace reluva {

const MetaEngine &nightfireMetaEngine() {
    static const nightfire::NightfireMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
