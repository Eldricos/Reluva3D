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

#include "common/content_code.h"
#include "engines/awe/content.h"
#include "engines/awe/attwn/files.h"
#include "engines/awe/formats/ac2.h"
#include "engines/awe/game/scene_page.h"
#include "engines/awe/games.h"
#include "engines/awe/translation.h"
#include "engines/awe/ui/page.h"

#include <memory>
#include <optional>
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

class AweMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "awe"; }
    const char *name() const override { return "AWE (Agatha Christie)"; }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        if (gameId == "attwn")
            return {"ac.exe"};
        if (gameId == "motoe")
            return {"motoe.exe", "ac.ico"};
        return {};
    }
    bool runsSeveralGames() const override { return true; }

    // Both setups' "Txt Files", beside the program, in an install and in
    // Reluva's import (docs/engines/awe/games/*/README.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != "attwn" && gameId != "motoe")
            return {};
        return {{"readme.txt", "Readme", ""}};
    }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return awe::detectGames(dir); }
    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        // The detection table's wording; GameInfo::title is the game window's own.
        const awe::GameInfo *game = awe::findGame(gameId);
        return {game && !game->variants.empty() ? game->variants.front().description : "", "", "", ""};
    }
    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return awe::planImport(source);
    }
    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return awe::addToImport(plan, file, message);
    }

    // Orient Express's Patch 1, offered on the release it's for, and kept
    // as an official layer (P9.5) from its setup program's cabinet.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        const awe::GameInfo *game = awe::findGame(gameId);
        const std::optional<bool> patched = game ? awe::patchedFolder(*game, dir) : std::nullopt;
        if (!patched)
            return {};
        return {*patched ? AddonStatus::kInstalled : AddonStatus::kAvailable, AddonStatus::kUnsupported};
    }
    AddonLayers addonLayers(const std::string &gameId) const override {
        const awe::GameInfo *game = awe::findGame(gameId);
        return game && game->patch.layer ? AddonLayers{game->patch.layer, ""} : AddonLayers{};
    }
    Error addOnLayers(const GameTarget &target, const ImportPlan &plan, bool expansion,
                      std::vector<OfficialLayerPlan> &out) const override {
        const awe::GameInfo *game = awe::findGame(target.gameId);
        if (!game || !game->patch.layer || expansion)
            return Error::fail("No add-on of " + target.description + "'s is known");
        if (plan.files.empty())
            return Error::fail(std::string(game->patch.label) + " has no files");
        auto files = std::make_shared<const ImportPlan>(plan);
        OfficialLayerPlan patch;
        patch.id = game->patch.layer;
        patch.kind = ContentKind::kOfficialPatch;
        patch.sourceRelease = std::string(kBaseContentRelease);
        patch.resultRelease = game->patch.release;
        for (const ImportPlan::File &file : files->files)
            patch.files.push_back(importLayerSource(files, file, file.to));
        out = {std::move(patch)};
        return Error::success();
    }

    // Mods are folders of files read over the game's: it has no mods of its
    // own to switch between.
    ContentSupport contentSupport() const override { return {true, false}; }
    std::vector<FileSignature> officialFiles(const std::string &gameId) const override {
        return awe::officialFiles(gameId);
    }
    std::optional<ContentLayout> contentLayout(const GameTarget &target) const override {
        const awe::GameInfo *game = awe::findGame(target.gameId);
        if (!game)
            return std::nullopt;
        return awe::contentLayout(game->title, target.path);
    }
    ContentGame contentGame(const GameTarget &target) const override {
        ContentGame game = MetaEngine::contentGame(target);
        game.capabilities.emplace_back(kContentScriptCapability);
        game.support.translations = awe::showsTranslations(target.gameId);
        return game;
    }
    Error translationFiles(const GameTarget &target, const std::vector<std::filesystem::path> &over,
                           std::unique_ptr<Archive> &files,
                           std::shared_ptr<const TranslationAdapter> &adapter) const override {
        const awe::GameInfo *game = awe::findGame(target.gameId);
        if (!game || !awe::showsTranslations(target.gameId))
            return MetaEngine::translationFiles(target, over, files, adapter);
        if (Error e = awe::openFilesUnder(game, target.path, over, files))
            return e;
        adapter = awe::translationAdapter(*game);
        return Error::success();
    }
    Error reviewContentCode(const GameTarget & /*target*/, const ContentSession &session,
                            ContentCodeReview &out) const override {
        ContentCodeReview review;
        if (Error e = reviewContentScripts(session, awe::scriptLimits().scriptBytes, review))
            return e;
        out = std::move(review);
        return Error::success();
    }
    std::optional<ContentScriptLimits> contentScriptLimits() const override { return awe::scriptLimits(); }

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

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        caps.actionBindings = gameId == "motoe" || gameId == "attwn";
        // Both games' registry settings hold no keys; their shortcuts are fixed.
        if (gameId == "motoe" || gameId == "attwn")
            caps.nativeControls = NativeControls::kLauncherOnly;
        caps.resume = gameId == "motoe";
        caps.manualPause = caps.resume;
        caps.minimumSafeFps = 30;
        caps.maximumSafeFps = caps.resume ? 60 : 0;
        if (gameId == "attwn") {
            caps.resumeRestriction = "Not yet checked for And Then There Were None.";
            caps.pauseRestriction = caps.resumeRestriction;
            caps.fpsRestriction = caps.resumeRestriction;
        }
        if (caps.actionBindings)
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
