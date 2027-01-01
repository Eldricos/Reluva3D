// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What engines' content-check commands share: a content system of their
// own for an installed game, in a scratch folder, started as the launcher
// starts one, and the game's files fingerprinted to compare runs.

#pragma once

#include "common/content_layout.h"
#include "common/content_manager.h"
#include "common/types.h"
#include "engines/engine.h"

#include <filesystem>
#include <map>
#include <set>
#include <string>

namespace reluva::tool {

/**
 * One installed game with a content system kept apart from the player's
 * (every file of it under a scratch folder): a profile with no mods, one
 * with the mods added as used, and the mods added as unused never in
 * either. The game's folder is only read.
 */
class ContentCheck {
public:
    /**
     * Sets it up in `scratch`, emptied first, for `game` (its engine, game
     * ID and folder; its target name is given here). With `keep`, a
     * content system kept there before is opened as it is, its mods,
     * layers and profiles with it, as the launcher opens the player's.
     */
    Error open(const std::filesystem::path &scratch, const GameTarget &game, bool keep = false);
    /**
     * A mod folder of `files` (names with '/', and their bytes) in the
     * scratch folder, registered; enabled in the modded profile if `used`.
     */
    Error addMod(const std::string &name, const std::map<std::string, std::string> &files, bool used);
    /**
     * The same mod as a player's package: `files` in a .zip of the
     * scratch folder, imported as the Mods window's Add Mod Package does,
     * laid out by `layout` (MetaEngine::contentLayout) where the game has
     * one, which must place it as it is.
     */
    Error addPackage(const std::string &name, const std::map<std::string, std::string> &files, bool used,
                     const ContentLayout *layout = nullptr);
    /**
     * A player's own package file, imported as Add Mod Package does it and
     * laid out by `layout`: each part taken, a car or track that the
     * player would name named `slot`, else its folder's own name.
     */
    Error addPackageFile(const std::string &name, const std::filesystem::path &package, bool used,
                         const ContentLayout &layout, const std::string &slot);
    /**
     * Have the modded profile take `resource` (the game's name for it) from
     * the mod added as `name`, whatever the order; empty for the game's own
     * release.
     */
    Error choose(const std::string &resource, const std::string &name);
    /** Enable the mod added as `name` in the modded profile, at the top of its order, or disable it. */
    Error use(const std::string &name, bool used);
    /**
     * The game as the launcher starts it with the empty or the modded
     * profile, its save folders in the scratch folder; warnings accepted,
     * the mods' code and patches run as `runCode` says.
     */
    Error launch(const MetaEngine &meta, bool modded, GameTarget &out);
    /**
     * The game's patch (or expansion, if `expansion`) at `from` kept as
     * official layers, as Apply Patch... or Add Expansion... keeps it
     * while the content system is on (P9.2): the game's folder isn't
     * written, and it plays them without a profile and with either.
     */
    Error addAddOn(const MetaEngine &meta, const std::filesystem::path &from, bool expansion);
    /** Select the empty or the modded profile, as launch() does. */
    Error select(bool modded);
    /**
     * The game as the launcher starts it in safe mode, with the profile
     * selected as it is: no session, the official layers it plays
     * without one.
     */
    Error launchSafe(const MetaEngine &meta, GameTarget &out);
    /** Whether the player agrees to the mods' code and patches when asked. */
    bool runCode = false;
    /** Where a mod added by `name` is: its folder, or where its package was unpacked. */
    std::filesystem::path modFolder(const std::string &name) const;
    /** Its content system, for what the launcher does beside starting a profile. */
    ContentManager &manager() { return _manager; }
    /** The content system's own files: its settings, profiles and stores. */
    std::filesystem::path dataFolder() const { return _scratch / "data"; }

    /**
     * The environment variable naming a file to which, when set, each
     * start first shares the identical files of the content system's
     * stores (ContentManager::shareIdenticalFiles, the Mods window's Share
     * Identical Files) and adds what it did. The step's own output is
     * unchanged, so its record still holds (T64).
     */
    static constexpr const char *kShareVariable = "RELUVA_CONTENT_SHARE";

private:
    // Shares the stores' identical files first if kShareVariable is set.
    Error shareFirst();
    std::filesystem::path _scratch;
    GameTarget _game;
    ContentManager _manager;
    std::string _empty;
    std::string _modded;
    std::map<std::string, std::string> _ids; // mods added, by name
};

/** Each regular file under `root`, by its path there ('/'), with its bytes' SHA-256. */
using FileDigests = std::map<std::string, std::string>;
FileDigests digestFiles(const std::filesystem::path &root);
/** A .zip of `files` (names with '/', and their bytes), each stored as it is. */
std::string storedZip(const std::map<std::string, std::string> &files);
/**
 * `bytes`, a Windows bitmap, with its pixels' bytes inverted: the same
 * size and format, each pixel another colour, or another of its palette's.
 * Unchanged if it isn't one.
 */
std::string invertedBitmap(const std::string &bytes);
/** The SHA-256 of some bytes, in hex. */
std::string digestBytes(const std::string &bytes);
/**
 * A patch (P6.7) to the program `file` that changes its time stamp's low
 * byte, in its header as loaded, which no code reads: one that shows it
 * applied without changing what the program does. Empty if `file` isn't
 * a program.
 * @param address Where it changes, as the program is loaded at its base.
 * @param after The byte it writes there.
 */
std::string stampPatch(const std::filesystem::path &file, uint32_t &address, uint8_t &after);
/**
 * Prints each name added, missing or different between two fingerprints
 * of the same thing, but those in `expected`, and how many; the number
 * found. `what` names it in the summary line.
 */
int compareDigests(const FileDigests &before, const FileDigests &after, const std::string &what,
                   const std::set<std::string> &expected = {});

/**
 * A copy of `base`'s game changed outside Reluva (`copy`) captured
 * against `base`'s folder as its release, in a content system of its own
 * in `scratch` (P6.9g): prints what is the same, what is kept, the
 * official files still missing, the programs and the player's own files
 * left out; checks the mod kept holds the files as they were and none of
 * the player's, with where they came from, and that neither folder
 * changed. The number of problems found, or 1 if it couldn't run.
 */
int captureCheck(const MetaEngine &meta, const GameTarget &base, const std::filesystem::path &copy,
                 const std::filesystem::path &scratch);

} // namespace reluva::tool
