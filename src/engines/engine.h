// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_addon.h"
#include "common/content_code.h"
#include "common/content_layout.h"
#include "common/content_official.h"
#include "common/content_session.h"
#include "common/detection.h"
#include "common/system.h"
#include "common/types.h"

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

/** A game the user has added, as stored in the config file. */
struct GameTarget {
    std::string target; // config section name, unique per install
    std::string engineId;
    std::string gameId;
    std::string description;
    std::filesystem::path path; // game data directory
    // Where the engine may keep files for this game (settings, saves); may
    // not exist yet. Set by the frontend.
    std::filesystem::path savePath;
    // Everything stored for it, the engine's own options among them
    // (MetaEngine::options and engineOptions), and the settings for every
    // game and for its engine's (common/settings.h), merged as
    // Config::settingsFor does: the most specific one set wins.
    std::map<std::string, std::string> settings;
    // What the selected mod profile may add, frozen for this run; null
    // plays the game as it is. Set by the frontend.
    std::shared_ptr<const ContentSession> content;
    // With a mod profile, savePath is the profile's own folder, and this
    // the game's, for what every profile shares (a CD key, the settings a
    // new profile starts from); without one, savePath. Set by the frontend.
    std::filesystem::path gameSavePath = {};
    // Without a mod profile, the official layers its own release choice
    // plays (ContentManager::vanillaLaunch), above path's files; with one,
    // content's plan has them instead. Set by the frontend.
    std::vector<OfficialContent> official = {};
};

/** The game's save folder whatever the mod profile: gameSavePath, or savePath where that's unset. */
inline std::filesystem::path sharedSavePath(const GameTarget &target) {
    return target.gameSavePath.empty() ? target.savePath : target.gameSavePath;
}

/**
 * Where `target`'s own files go under `root`, every game's: gameSavePath a
 * folder named after the target, and savePath, with a mod profile, that
 * profile's in it (profiles/<profile ID>), so no two profiles share saves,
 * settings or downloads.
 */
inline void setSavePaths(GameTarget &target, const std::filesystem::path &root) {
    target.gameSavePath = root / target.target;
    target.savePath = target.gameSavePath;
    if (target.content)
        target.savePath = target.gameSavePath / "profiles" / target.content->scope().profileId;
}

/**
 * A choice the launcher offers for a game, stored with it as `key` = "1"
 * or "0".
 */
struct GameOption {
    std::string key;
    std::string label;
    std::string tooltip;
    bool defaultOn = true;
    // A list to pick from instead of a checkbox: each value (kept in the
    // entry's settings) and what's shown for it; the first is the default.
    std::vector<std::pair<std::string, std::string>> choices;
};

/** A running game. Created by its MetaEngine, run once, then destroyed. */
class Engine {
public:
    virtual ~Engine() = default;

    /** Runs the game until the player quits or asks to return to the launcher. */
    virtual Error run() = 0;
};

/**
 * Static description of an engine: its name, how to recognise its games,
 * and how to create an instance.
 */
class MetaEngine {
public:
    virtual ~MetaEngine() = default;

    /**
     * The engine's short id, as in engines.cfg and the config file's
     * "engine" keys, and its name as shown to the user.
     */
    ///@{
    virtual const char *id() const = 0;
    virtual const char *name() const = 0;
    ///@}

    /** Its games found in `dir`, each release that matches: none if there are none. */
    virtual std::vector<DetectedGame> detect(const std::filesystem::path &dir) const = 0;
    /**
     * The games in `source` that can be imported (copied into a folder of
     * their own to run from): none unless the engine knows how.
     */
    virtual std::vector<ImportPlan> planImport(const std::filesystem::path & /*source*/) const { return {}; }
    /** The choices it offers for the game in `dir` (none by default). */
    virtual std::vector<GameOption> options(const std::string & /*gameId*/,
                                            const std::filesystem::path & /*dir*/) const {
        return {};
    }
    /**
     * Settings for all of the engine's games, which each game can also set
     * for itself: the launcher shows them under Settings (for all its
     * games) and with each game, and the game gets them in its
     * GameTarget::settings, merged (Config::settingsFor). Each GameOption's
     * first choice (or defaultOn) is what it is when set nowhere.
     */
    virtual std::vector<GameOption> engineOptions() const { return {}; }
    /**
     * Adds what `file` holds for `plan`'s game (its patch: the patched
     * files, in place of the plan's own).
     * @return False, with why in `message`, if it isn't one the engine knows.
     */
    virtual bool addToImport(ImportPlan & /*plan*/, const std::filesystem::path & /*file*/,
                             std::string &message) const {
        message = "not a file Reluva can use for this game";
        return false;
    }
    /**
     * The mod profile choices it applies at launch: none until its content
     * adapter has passed the adapter acceptance checks
     * (docs/common/content-system.md).
     */
    virtual ContentSupport contentSupport() const { return {}; }
    /**
     * The game in `target` as the mod resolver sees it. By default a single
     * release, told apart only by its folder; an engine that can verify its
     * releases (Phase 4) describes them instead.
     */
    virtual ContentGame contentGame(const GameTarget &target) const {
        return baseContentGame(id(), target.gameId, "folder:" + target.path.generic_string(), contentSupport());
    }
    /**
     * The official layers `target`'s own folder holds that can be kept as
     * layers instead (ContentManager::keepOfficialLayers), in the order
     * they apply, with `played` the ones its entry plays now. None by
     * default.
     */
    virtual std::vector<OfficialLayerSplit> officialLayersIn(const GameTarget & /*target*/,
                                                             std::vector<std::string> &played) const {
        played.clear();
        return {};
    }
    /**
     * The add-ons `target`'s own folder holds, which a launch with a mod
     * profile leaves out, in the order the game reads them, the one it
     * reads under the others first. None by default, for an engine that
     * plays its folder under a profile as it is.
     */
    virtual std::vector<ContentAddOn> addOnsIn(const GameTarget & /*target*/) const { return {}; }
    /**
     * The files of `gameId`'s official releases and patches the engine
     * knows, by signature: an install's file that matches one is official,
     * though the player hasn't imported it (ContentManager::surveyInstall).
     * Only signatures with an MD5 and a size count. None by default.
     */
    virtual std::vector<FileSignature> officialFiles(const std::string & /*gameId*/) const { return {}; }
    /**
     * The player's own files in `gameId`'s folder, by name ('/' between
     * folders, any case): a CD key, or a file naming their machine or
     * holding their progress, never kept in a mod made from an install
     * (ContentManager::surveyInstall). A name ending in '/' is a folder of
     * them, such as the saved games'. None by default.
     */
    virtual std::vector<std::string> secretFiles(const std::string & /*gameId*/) const { return {}; }
    /**
     * The game code `target` would run that it didn't ship with, under
     * `session` (its content, with its save paths set): its mods'
     * (reviewContentCode) and what it downloaded into its save folder
     * (reviewLocalCode), for the player to agree to before it runs. None
     * by default, for an engine that runs no such code or never lets it
     * through.
     */
    virtual Error reviewContentCode(const GameTarget &target, const ContentSession &session,
                                    ContentCodeReview &out) const {
        (void)target;
        (void)session;
        out = ContentCodeReview();
        return Error::success();
    }
    /**
     * What a mod's script may use in this engine's games (P6.8), for the
     * launcher to show a script's settings with; none for an engine that
     * runs no scripts.
     */
    virtual std::optional<ContentScriptLimits> contentScriptLimits() const { return std::nullopt; }
    /**
     * Where `target`'s game keeps its files, for a mod's package to be
     * checked against before it's unpacked (checkContentLayout); none for
     * an engine that unpacks a package as it is.
     */
    virtual std::optional<ContentLayout> contentLayout(const GameTarget & /*target*/) const { return std::nullopt; }
    /** The game in `target`, ready to run; `system` must outlive it. */
    virtual std::unique_ptr<Engine> create(System &system, const GameTarget &target) const = 0;
};

} // namespace reluva
