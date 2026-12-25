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
 * a file: the folder it was installed to, and CD 2 (a copy of its files,
 * or an .iso or cue sheet of it), in `source` or the folders directly in
 * it. The install is copied but for its copy protection's, installer's and
 * EA's support files; CD 2 adds the mission movies the install lacks.
 * Empty if neither is there; without the install, `incomplete` says to
 * add it, and with its bond folder unread, that it couldn't be read.
 * @param engine finds the install, by its detection.
 */
std::vector<ImportPlan> planImport(const MetaEngine &engine, const std::filesystem::path &source);

/**
 * Adds to `plan` what planImport finds in `source` that the plan lacks:
 * the install, or CD 2's movies.
 * @return False, with why in `message`, if `source` holds neither, or
 * only files the plan has already.
 */
bool addToImport(const MetaEngine &engine, ImportPlan &plan, const std::filesystem::path &source, std::string &message);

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
