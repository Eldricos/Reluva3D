// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/config.h"
#include "engines/engine.h"

#include <filesystem>
#include <string>
#include <vector>
#include <atomic>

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

} // namespace reluva::maintenance
