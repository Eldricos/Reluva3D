// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The AWE Productions engine (clean-room reimplementation): Agatha
// Christie: Murder on the Orient Express, and And Then There Were None (its
// files only, so far). See docs/engines/awe/README.md.
//
// Everything in this engine must come from the game's data files, observed
// behaviour of the original, or documented reverse engineering of a legally
// owned copy. Never from leaked source code. See CONTRIBUTING.md.
//
// The game is ScenePage (game/scene_page.h), started at its main menu;
// each game's own code is in its folder (motoe/, attwn/), described to the
// rest in games.h. The data viewer is in pages/, built into reluva-viewer
// only.

#include "common/stream.h"
#include "common/verify.h"
#include "engines/engine.h"

#include "engines/awe/attwn/files.h"
#include "engines/awe/formats/ac2.h"
#include "engines/awe/game/scene_page.h"
#include "engines/awe/games.h"
#include "engines/awe/ui/page.h"

#include <memory>
#include <string_view>
#include <string>
#include <vector>

namespace reluva {

namespace {

class AweEngine : public Engine {
public:
    AweEngine(System &system, GameTarget target) : _sys(system), _target(std::move(target)) {}

    Error run() override {
        const awe::GameInfo *game = awe::findGame(_target.gameId);
        if (!game)
            return Error::fail("No AWE game has the id '" + _target.gameId + "'");
        if (!game->playable)
            return Error::fail(_target.description + " can't be played yet, only looked at in reluva-viewer");
        const std::string title = game->title;
        return awe::runPages(
            _sys, _target,
            [&title, this](awe::ViewerContext &ctx) {
                std::vector<std::unique_ptr<awe::Page>> pages;
                auto page = std::make_unique<awe::ScenePage>(ctx, title);
                page->setResumeSave(_target.resumeSave);
                page->configureInput(_target.settings);
                pages.push_back(std::move(page));
                return pages;
            },
            "scenes (Locations/**/*.ac2)");
    }

private:
    System &_sys;
    GameTarget _target;
};

// The release a folder holds, by its files' signatures; null for none
// the table knows (an unknown release's fallback included).
const GameVariant *knownRelease(const std::string &gameId, const std::filesystem::path &dir) {
    const awe::GameInfo *game = awe::findGame(gameId);
    if (!game || dir.empty())
        return nullptr;
    for (const DetectedGame &found : awe::detectGames(dir))
        if (found.gameId == gameId)
            for (const GameVariant &v : game->variants)
                if (found.description == v.description)
                    return &v;
    return nullptr;
}

bool isPatch(const GameVariant &release) {
    return std::string_view(release.description).ends_with(", patch 1");
}

class AweMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "awe"; }
    const char *name() const override { return "AWE (Agatha Christie)"; }

    // Each program, then the ac.ico setup puts beside it (all three
    // installs have one).
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == "attwn")
            return {"ac.exe", "ac.ico"};
        if (gameId == "motoe")
            return {"motoe.exe", "ac.ico"};
        if (gameId == "euts")
            return {"euts.exe", "ac.ico"};
        return {};
    }
    bool runsSeveralGames() const override { return true; }

    // The setups' "Txt Files", beside the program, in an install and in
    // Reluva's import (docs/engines/awe/games/*/README.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (!awe::findGame(gameId))
            return {};
        return {{"readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return awe::detectGames(dir); }
    // The plain name, the release from the files: 1.0, or the patch 1
    // Orient Express and Evil Under the Sun had (systems/releases.md).
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const awe::GameInfo *game = awe::findGame(gameId);
        if (!game || game->variants.empty())
            return {};
        GameTitleInfo info{game->variants.front().description, "", "", ""};
        if (const GameVariant *release = knownRelease(gameId, dir)) {
            info.version = isPatch(*release) ? "Patch 1" : "1.0";
            info.language = release->language == "en" ? "English" : "";
        }
        return info;
    }
    // Reluva can't apply the patches' installers, so a game without one
    // stays unsupported rather than available.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameAddons out;
        if (const GameVariant *release = knownRelease(gameId, dir); release && isPatch(*release))
            out.patch = AddonStatus::kInstalled;
        return out;
    }
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return awe::planImport(source);
    }
    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return awe::addToImport(plan, file, message);
    }

    // The release's files, every scene the game can enter (where the scene
    // page lists them) through the scene reader, and And Then There Were
    // None's scrambled text files (.act) as the game unscrambles them.
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        const awe::GameInfo *game = awe::findGame(gameId);
        if (!game)
            return MetaEngine::verifyGameFiles(gameId, dir);
        std::vector<FileCheck> checks = releaseChecks(game->variants, game->fallback, gameId, dir);
        const bool ac1 = std::string(game->flow.scenes) == ".ac1";
        const FileTest scene = [ac1](const std::filesystem::path &file) -> std::string {
            std::vector<uint8_t> data;
            awe::Ac2Scene parsed;
            if (!readFile(file, data))
                return "can't be read";
            const Error err = ac1 ? awe::parseAc1(data, parsed) : awe::parseAc2(data, parsed);
            return err ? err.message : std::string();
        };
        for (const char *folder : {"Locations", "Cutscenes", "Interface/Scenes"})
            for (FileCheck &check : filesIn(dir, folder, {game->flow.scenes}, scene, true))
                checks.push_back(std::move(check));
        if (gameId == "attwn")
            for (FileCheck &check : filesIn(
                     dir, "", {".act"},
                     [](const std::filesystem::path &file) -> std::string {
                         std::vector<uint8_t> act;
                         std::vector<uint8_t> text;
                         if (!readFile(file, act))
                             return "can't be read";
                         const Error err = awe::attwn::unscrambleText(act, text);
                         return err ? err.message : std::string();
                     },
                     true))
                checks.push_back(std::move(check));
        return verifyFiles(dir, checks);
    }

    // All three games run on the same scene page, timed by getMillis, so
    // what was reviewed for Orient Express (docs/gameplay-integration.md)
    // holds for them: Continue Game by the page's own load, pause and a
    // 30-60 cap outside puzzles and movies, which opt out as they run.
    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        const awe::GameInfo *game = awe::findGame(gameId);
        if (!game || !game->playable) {
            caps.resumeRestriction = "Can't be played yet, only looked at in reluva-viewer.";
            caps.pauseRestriction = caps.resumeRestriction;
            caps.fpsRestriction = caps.resumeRestriction;
            return caps;
        }
        caps.actionBindings = true;
        // The games' registry settings hold no keys; their shortcuts are fixed.
        caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resume = true;
        caps.manualPause = true;
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = 60;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        return awe::ScenePage::localSaves(target);
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        const awe::GameInfo *game = awe::findGame(gameId);
        return game && gameplayCapabilities(gameId).actionBindings ? awe::ScenePage::inputActions(game->flow.letterKeys)
                                                                   : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<AweEngine>(system, target);
    }
};

} // namespace

const MetaEngine &aweMetaEngine() {
    static const AweMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
