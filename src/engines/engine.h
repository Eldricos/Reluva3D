// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/input_actions.h"
#include "common/system.h"
#include "common/types.h"

#include <filesystem>
#include <map>
#include <memory>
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
    std::string resumeSave; ///< Empty starts normally; otherwise an engine-owned validated save ID.
    // Optional frontend-owned configuration, valid only during this game session.
    Config *bindingConfig = nullptr;
};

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

/** A game built into Reluva (MetaEngine::includedGames). */
struct IncludedGame {
    std::string title;
    std::string note; // what it is, in a sentence for the player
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
     * For an engine whose games can be made in Reluva: what a new one
     * starts as and how to go on from there, in a sentence or two for the
     * person making it. The launcher offers Create Game then; empty when
     * there's no making games.
     */
    virtual std::string newGameNote() const { return {}; }
    /**
     * Makes a new game called `title` in `dir`, which is empty or not there
     * yet: one that detect() finds, ready to be played and gone on with.
     */
    virtual Error makeNewGame(const std::filesystem::path & /*dir*/, const std::string & /*title*/) const {
        return Error::fail("This engine's games can't be made in Reluva");
    }
    /**
     * The games built into Reluva that a copy can be made of, to play or to
     * change: Create Game offers them beside an empty one, if newGameNote()
     * says anything.
     */
    virtual std::vector<IncludedGame> includedGames() const { return {}; }
    /** Makes a copy of includedGames()[which] called `title` in `dir`, as makeNewGame() makes an empty one. */
    virtual Error copyIncludedGame(size_t /*which*/, const std::filesystem::path & /*dir*/,
                                   const std::string & /*title*/) const {
        return Error::fail("This engine has no games of its own");
    }
    /**
     * For an engine whose games can be sent to someone in one file: what
     * its name ends in, without the dot. The launcher offers Open Game File
     * then, for those and .zip files; empty when there are none.
     */
    virtual std::string gameFileType() const { return {}; }
    /**
     * Makes such a file's game in `dir`, which is empty or not there yet: one
     * that detect() finds, ready to play. The file can be anything at all.
     */
    virtual Error openGameFile(const std::filesystem::path & /*file*/, const std::filesystem::path & /*dir*/) const {
        return Error::fail("This engine's games don't come in one file");
    }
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
