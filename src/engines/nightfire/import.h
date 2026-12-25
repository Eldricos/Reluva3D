// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "engines/engine.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::nightfire {

/**
 * The import of the game from `source`, or the folder holding it when it's
 * a file: the folder it was installed to, CD 1 and CD 2 (each a copy of its
 * files, or an .iso or cue sheet of it), in `source` or the folders
 * directly in it, and CD 2 above `source` too when it's a copy's own
 * Nightfire folder or one in that. The install is copied but for its copy
 * protection's, installer's and EA's support files; CD 1 gives its
 * Nightfire folder and the readme, and nothing else of the disc; CD 2 adds
 * the mission movies the plan lacks. Empty if none is there; with neither
 * the install nor CD 1, `incomplete` says to add one, and with their bond
 * folder unread, that it couldn't be read.
 * @param engine finds the install, and CD 1's game folder in a copy of its
 * files, by its detection.
 */
std::vector<ImportPlan> planImport(const MetaEngine &engine, const std::filesystem::path &source);

/**
 * Adds to `plan` what planImport finds in `source` that the plan lacks:
 * the install or CD 1, or CD 2's movies.
 * @return False, with why in `message`, if `source` holds none of them, or
 * only files the plan has already.
 */
bool addToImport(const MetaEngine &engine, ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * The releases detection finds by `files`, as MetaEngine::detect finds
 * them in a folder; for CD 1's image too. Defined beside detection's
 * tables, in nightfire.cpp.
 */
std::vector<DetectedGame> detectRelease(const FileLookup &files);

/**
 * Whether a file of the install, by its path there ('/' between folders,
 * any case), is left behind by the import: SafeDisc's files, the
 * installer's uninstaller and log, and EA's support programs, but for the
 * readme among them.
 */
bool skippedByImport(const std::string &relative);

/**
 * How many of CD 2's mission movies the game in `dir` lacks, as a
 * sentence or two for the player saying how to add them; empty when it
 * has them all.
 */
std::string missingMovies(const std::filesystem::path &dir);

/** The names of CD 2's mission movies, as the install has them in bond/movies. */
const std::vector<std::string> &missionMovies();

} // namespace reluva::nightfire
