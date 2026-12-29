// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_addon.h"
#include "common/content_code.h"
#include "common/content_layout.h"
#include "common/content_official.h"
#include "common/content_session.h"
#include "common/detection.h"
#include "common/input_actions.h"
#include "common/system.h"
#include "common/translation.h"
#include "common/translation_files.h"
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
    // For a list of saves (MetaEngine::savedGames) under a mod profile,
    // which has no session: the native mod the profile plays, with
    // `official` its layers (ContentManager::playedContent). Set by the
    // frontend.
    std::optional<ContentNativeMod> nativeMod = {};
    std::string resumeSave = {}; ///< Empty starts normally; otherwise an engine-owned validated save ID.
    // Optional frontend-owned configuration, valid only during this game session.
    Config *bindingConfig = nullptr;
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
 * or "0"; or one of a list, or a line of text.
 */
struct GameOption {
    std::string key;
    std::string label;
    std::string tooltip;
    bool defaultOn = true;
    // A list to pick from instead of a checkbox: each value (kept in the
    // entry's settings) and what's shown for it; the first is the default.
    std::vector<std::pair<std::string, std::string>> choices;
    // A line typed in instead, empty by default (an engine's own settings
    // alone, engineOptions): `choices` and `defaultOn` aren't used.
    bool text = false;
    // With `text`: it's a file, which the launcher can browse for, with these
    // endings ("sf2;dls").
    std::string fileTypes;
};

/** Installed add-on status, determined from the actual game files.
 * Unsupported is the default: engines opt in only for implemented add-ons.
 */
enum class AddonStatus { kUnsupported, kAvailable, kInstalled };
/** Structured title information; unknown fields are left empty. */
struct GameTitleInfo {
    std::string name;
    std::string expansion;
    std::string version;
    std::string language;
};

/** What's known of a game's patch and expansion. */
struct GameAddons {
    AddonStatus patch = AddonStatus::kUnsupported;
    AddonStatus expansion = AddonStatus::kUnsupported;
};

/**
 * The official layers a game's patch and expansion are kept as, by id:
 * once one is stored for a game, the launcher counts that add-on as
 * installed. Empty for an add-on the engine can't keep apart.
 */
struct AddonLayers {
    std::string patch;
    std::string expansion;
};

/** An engine-validated save, with an opaque identifier understood only by that engine. */
struct SavedGameInfo {
    std::string id;
    std::string label;
    int64_t modified = 0; ///< Unix seconds (UTC); zero means unknown.
};

/** An input action in a particular gameplay context, not a global key substitution. */
using InputAction = input::Action;

/** Which joystick events the game takes: the device's own, or calibrated ones. */
enum class JoystickEventMode { kUnspecified, kRaw, kNormalized };

/** What a game's own key configuration is to the launcher's bindings. */
enum class NativeControls {
    kUnreviewed,   ///< Not yet decided; the launcher says nothing.
    kLauncherOnly, ///< The game has no key configuration: the launcher's bindings are its controls.
    kSynced,       ///< Kept in step with the launcher's bindings, opted into per target.
    kLimited,      ///< Has one that can't be kept in step; nativeControlsNotice says how it behaves.
};

/** Engine opt-in for features whose safety depends on simulation or input handling. */
struct GameplayCapabilities {
    bool resume = false;
    bool actionBindings = false;
    NativeControls nativeControls = NativeControls::kUnreviewed;
    std::string nativeControlsNotice; ///< kLimited: what the game's own controls still change.
    bool manualPause = false;
    int maximumSafeFps = 0;  ///< Zero: do not expose a shared FPS override yet.
    int minimumSafeFps = 30; ///< Minimum supported explicit limit; zero remains engine default.
    JoystickEventMode joystickEventMode = JoystickEventMode::kUnspecified;
    int joystickEventPlayers = 1;
    /** Players at one computer who each need their own controls; turn-taking games share one set. */
    int localPlayers = 1;
    /** Whether the game uses pedals, a shifter and a transmission, so the launcher offers them. */
    bool drivingControls = false;
    std::string fpsRestriction;    ///< Why the shared presentation cap is unavailable.
    std::string resumeRestriction; ///< Why Continue Game isn't offered, where it isn't.
    std::string pauseRestriction;  ///< Why manual pause isn't offered, where it isn't.
};

/** A document that came with a game: its manual, a tutorial, a readme. */
struct GameDocument {
    std::string file;   ///< Relative to the install, '/' between folders, found in any case.
    std::string label;  ///< What it is, as the launcher names it: "Tutorial (PDF)".
    std::string reader; ///< Empty: the platform's viewer opens it. Else where Reluva shows it instead.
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
    /**
     * Whether the engine is made to run several games, Reluva's or not
     * yet: the launcher's Settings offers settings for all its games only
     * then. An engine named for its one game has no use for them beside
     * the game's own.
     */
    virtual bool runsSeveralGames() const { return false; }

    /** Its games found in `dir`, each release that matches: none if there are none. */
    virtual std::vector<DetectedGame> detect(const std::filesystem::path &dir) const = 0;
    /**
     * The games in `source` that can be imported (copied into a folder of
     * their own to run from): none unless the engine knows how.
     */
    virtual std::vector<ImportPlan> planImport(const std::filesystem::path & /*source*/) const { return {}; }
    /** Check an installation's required files. Detection is the minimum check;
     * override for a more comprehensive manifest or archive verification.
     */
    virtual Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const {
        for (const auto &game : detect(dir))
            if (game.gameId == gameId)
                return Error::success();
        return Error::fail("Required detection files are missing, damaged or unrecognized");
    }
    /**
     * Why the game found in `dir` can't be played from there as it is (the
     * files it reads from its CDs as it runs aren't there, say), as a
     * sentence for the person adding it; empty when it can. The launcher
     * won't add or locate such a folder: it asks for what's missing, and
     * imports the game with it (planImport, addToImport) instead.
     * The last argument is the library entry's settings, when there's one
     * already (Locate Game): where they say the game looks too.
     */
    virtual std::string missingParts(const std::string & /*gameId*/, const std::filesystem::path & /*dir*/,
                                     const std::map<std::string, std::string> & /*settings*/) const {
        return {};
    }
    /**
     * What the game in `dir` plays without, though it can be played: music
     * or movies left on the CD, game modes only the CD has. A sentence or
     * two for the player, saying how to add it; empty when nothing is
     * missing. Unlike missingParts, the game is still added, and the
     * launcher shows this beside it.
     */
    virtual std::string missingContent(const std::string & /*gameId*/, const std::filesystem::path & /*dir*/) const {
        return {};
    }
    /** Optional structured release information for the window title. */
    virtual GameTitleInfo titleInfo(const std::string & /*gameId*/, const std::filesystem::path & /*dir*/) const {
        return {};
    }
    /** Whether supported patches and expansions can still be added to this install. */
    virtual GameAddons addons(const std::string & /*gameId*/, const std::filesystem::path & /*dir*/) const {
        return {};
    }
    /** Optional ordered relative paths to original executable or icon files. */
    virtual std::vector<std::string> iconCandidates(const std::string & /*gameId*/) const { return {}; }
    /** The documents an install of the game may hold, whether or not this one does. */
    virtual std::vector<GameDocument> documents(const std::string & /*gameId*/) const { return {}; }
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
     * Why it takes neither mods nor translations yet, for the launcher's
     * Mods window; empty for an engine whose contentSupport names any.
     * Every engine gives one or the other (tests/engines/content.cpp).
     */
    virtual std::string contentNotYet() const { return {}; }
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
    /** The layers its add-ons are kept as (addOnLayers); none by default. */
    virtual AddonLayers addonLayers(const std::string & /*gameId*/) const { return {}; }
    /**
     * The official layers an add-on is kept as for `target`, in the order
     * they apply, in place of writing it into the game's folder: `plan` is
     * what addToImport made of the add-on on an empty plan. Each layer's
     * files are written from the plan's (importLayerSource), with the
     * names and releases officialLayersIn would give them, so a layer kept
     * this way is the one a folder patched before is split into.
     * @param expansion Whether it came from Add Expansion..., not Apply Patch....
     */
    virtual Error addOnLayers(const GameTarget & /*target*/, const ImportPlan & /*plan*/, bool /*expansion*/,
                              std::vector<OfficialLayerPlan> & /*out*/) const {
        return Error::fail("This game's add-ons can't be kept as official releases");
    }
    /**
     * The add-ons `target`'s own folder holds, which a launch with a mod
     * profile leaves out, in the order the game reads them, the one it
     * reads under the others first. None by default, for an engine that
     * plays its folder under a profile as it is.
     */
    virtual std::vector<ContentAddOn> addOnsIn(const GameTarget & /*target*/) const { return {}; }
    /**
     * `target`'s files as its release has them (not as a profile's mods
     * change them), the folders `over` laid over them in order (an
     * add-on's files, as its official layer has them), and the adapter
     * that finds and replaces their text (common/translation_files.h).
     * Refused by default, for a game whose engine can't show a translation
     * (ContentSupport::translations).
     */
    virtual Error translationFiles(const GameTarget & /*target*/, const std::vector<std::filesystem::path> & /*over*/,
                                   std::unique_ptr<Archive> & /*files*/,
                                   std::shared_ptr<const TranslationAdapter> & /*adapter*/) const {
        return Error::fail("This game can't show a translation yet");
    }
    /** How far the translation pack in `pack` is with `target`'s text (translationFiles). */
    Error translationProgress(const GameTarget &target, const std::filesystem::path &pack,
                              TranslationProgress &out) const;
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
    /** Declare only capabilities verified for this game and its supported modes. */
    virtual GameplayCapabilities gameplayCapabilities(const std::string &gameId) const {
        (void)gameId;
        return {};
    }
    /** Enumerate valid native saves without modifying them. */
    virtual std::vector<SavedGameInfo> savedGames(const GameTarget &target) const {
        (void)target;
        return {};
    }
    /** Declare stable action IDs and contexts; engines consume the corresponding bindings. */
    virtual std::vector<InputAction> inputActions(const std::string &gameId) const {
        (void)gameId;
        return {};
    }
    /** The game in `target`, ready to run; `system` must outlive it. */
    virtual std::unique_ptr<Engine> create(System &system, const GameTarget &target) const = 0;
};

} // namespace reluva
