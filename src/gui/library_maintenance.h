// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/config.h"
#include "engines/engine.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include <atomic>
#include <utility>

namespace reluva::maintenance {

/** Format a save timestamp in local time, or return an unknown-date label. */
std::string saveDateLabel(int64_t modified);
/** Compare inputs that affect save discovery. */
bool sameSaveContext(const GameTarget &a, const GameTarget &b);
/** Sort newest first and discard empty or ambiguous identifiers. */
std::vector<SavedGameInfo> normalizeSaves(std::vector<SavedGameInfo> saves);
/** A target name safe to use as one directory component. */
bool safeTarget(const std::string &name);
/** Check portable target identity, including removed targets unless explicitly excluded. */
bool targetTaken(const Config &config, const std::string &name, bool includeRemoved = true);
/**
 * Keeps a target's play statistics (last played, time played, launches)
 * for its game, by engine and game id, so they outlive its removal: kept
 * ones are added to, the latest last-played date winning.
 */
void keepPlayHistory(Config &config, const std::string &target);
/**
 * Gives a target its game's kept play statistics, added to its own, and
 * forgets them; nothing when none were kept.
 */
void restorePlayHistory(Config &config, const std::string &target);
/**
 * Returns a game's own settings to their defaults, the engine's and
 * Reluva's then applying: every key of its section but what isn't a
 * setting (its identity and install, play history, date added,
 * favourite, collections, recorded shortcuts). Its files are untouched.
 * @return The keys removed, sorted.
 */
std::vector<std::string> resetGameSettings(Config &config, const std::string &target);
/** A name in `parent` for a working folder: `prefix` and the time, so it won't be one already there. */
std::filesystem::path uniqueChild(const std::filesystem::path &parent, const std::string &prefix);
/** The file in an installation Reluva made that names the target it made it for. */
inline constexpr const char *kOwnerMarker = ".reluva-install-owner";
/** Whether `path` is, holds or is inside the player's own data in `dataDir`: saves, icons or settings. */
bool overlapsPersonalData(const std::filesystem::path &path, const std::filesystem::path &dataDir);
/**
 * Whether `path` is an installation Reluva made for `target`, and so may
 * delete: the target's import_owned setting and the folder's owner
 * marker both say so (an import can be made in any folder), and the
 * folder is neither a library folder nor holds one, holds no one else's
 * game or personal data, and holds no links or special files. Reads the
 * whole folder.
 */
bool ownedInstall(const Config &config, const std::string &target, const std::filesystem::path &path,
                  const std::filesystem::path &libraryDir, const std::vector<std::string> &libraryFolders);
/** Records `dir`, which Reluva made, as `target`'s installation (the owner marker). */
Error markInstallOwner(const std::filesystem::path &dir, const std::string &target);
/**
 * Every folder and file in `dir`, with each file's size and modification
 * time, as one string to compare with a later one. None when the folder
 * can't be read whole or holds a link or special file.
 */
std::optional<std::string> folderState(const std::filesystem::path &dir);
/** How removeUnchangedFolder ended. */
struct RemovedFolder {
    /** How much of it is gone. */
    enum class Outcome {
        kRemoved, ///< all of it
        kKept,    ///< none of it
        kPartly   ///< some files couldn't be deleted
    } outcome = Outcome::kKept;
    std::string detail; ///< why, and where what's left is, for kKept and kPartly
};
/**
 * Deletes `dir` only if it is still as `state` (folderState) recorded it:
 * it is renamed aside, compared, then deleted, or renamed back if it
 * changed.
 */
RemovedFolder removeUnchangedFolder(const std::filesystem::path &dir, const std::string &state);
/** Compare paths, resolving existing symlinks and redundant components. */
bool sameFolder(const std::filesystem::path &a, const std::filesystem::path &b);
/** Whether one path contains the other, including equality. */
bool overlaps(const std::filesystem::path &a, const std::filesystem::path &b);
/** Copy an installation into a new directory and compare every file byte-for-byte.
 * The source is never modified. A failed copy removes only the newly created destination.
 */
Error copyVerifiedInstall(const std::filesystem::path &source, const std::filesystem::path &destination,
                          const std::atomic<bool> &cancel, bool skipActiveLogs = false);
/** Open a directory in the platform's file manager. */
Error openFolder(const std::filesystem::path &path);
/** Open a file with the program the platform gives its type (a PDF viewer, say). */
Error openFile(const std::filesystem::path &path);
/**
 * The file to open to read a game's document: itself, or for a Windows
 * Write one, which few computers have a program for, a web page made of it
 * in the folder `pages`.
 */
Error documentToOpen(const std::filesystem::path &document, const std::string &title,
                     const std::filesystem::path &pages, std::filesystem::path &out);
/** Export settings and engine-managed saves into a new backup directory. */
Error backupGame(const Config &config, const std::string &target, const std::filesystem::path &saveRoot,
                 const std::filesystem::path &destination);
/** Restore a matching backup, retaining the old save directory and install identity. */
Error restoreGame(Config &config, const std::string &target, const std::filesystem::path &saveRoot,
                  const std::filesystem::path &source);
/** Export the library configuration, without original files or save data. */
Error exportLibrary(const Config &config, const std::filesystem::path &destination);
/** Merge new library entries without overwriting existing targets. */
Error importLibrary(Config &config, const std::filesystem::path &source, size_t &added, size_t &skipped);

/**
 * A folder's name for a game with this title, safe on every system: small
 * letters, digits and hyphens. "new-game" when nothing of it can be kept.
 */
std::string folderNameFor(const std::string &title);
/**
 * Makes a new game of an engine's (MetaEngine::makeNewGame) in `dir`, which
 * must be empty or not there yet, and finds it there. A failure leaves
 * nothing behind.
 * @param included the engine's included game to make a copy of, by its
 *        place in MetaEngine::includedGames; none for an empty game
 */
Error createGame(const MetaEngine &engine, const std::filesystem::path &dir, const std::string &title,
                 DetectedGame &made, std::optional<size_t> included = std::nullopt);
/**
 * The same with a game someone packed into one file (MetaEngine::openGameFile),
 * by the first engine that can. An error when none can is from the engine
 * the file's name is for.
 */
Error openGameFile(const std::filesystem::path &file, const std::filesystem::path &dir, DetectedGame &made);

/** The target that already has `game` in the folder `path`, or "" if none has. */
std::string duplicateTarget(const Config &config, const DetectedGame &game, const std::string &path);

/** What Locate Game found in a folder. */
struct LocateResult {
    /** Whether it's the target's game, and can be used. */
    enum class Outcome {
        kLocated,      ///< the game is there: the target points at it now
        kOtherTarget,  ///< the game is there, but another target already has that folder
        kPartsMissing, ///< the game is there, but can't be played from there as it is (MetaEngine::missingParts)
        kNotThere      ///< the folder doesn't hold the target's game
    } outcome = Outcome::kNotThere;
    std::string otherTarget; ///< for kOtherTarget
    DetectedGame game;       ///< for kPartsMissing: the game found
    std::string missing;     ///< for kPartsMissing: why, from the engine
};
/**
 * Points `target` at `path` when the folder holds its game (same engine
 * and game id) and the game can be played from there, by the engine and
 * the target's own settings: the path (portable_path too, under
 * `dataDir`), and the description, language and platform found there. A
 * target that changes folder loses import_owned, so Remove won't delete a
 * folder Reluva didn't make. Leaves `config` unsaved, and unchanged unless
 * located.
 * @param requireParts false to skip the engine's missingParts check: a
 *        developer's choice (Discs Needed's Use Folder as It Is).
 */
LocateResult locateGame(Config &config, const std::string &target, const std::filesystem::path &path,
                        const std::filesystem::path &dataDir, bool requireParts = true);

/**
 * Every game found in `root` and the folders below it, with the folder it
 * was found in. Links to folders aren't followed, so a loop or another
 * drive isn't walked. Stops early when `cancel` is set, keeping what was
 * found; `problem` says why if the walk couldn't finish.
 */
std::vector<std::pair<DetectedGame, std::string>> scanForGames(const std::filesystem::path &root,
                                                               const std::atomic<bool> &cancel, std::string &problem);

} // namespace reluva::maintenance
