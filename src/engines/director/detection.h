// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::director {

constexpr const char *kBattlegammonId = "battlegammon";

/** The releases the engine recognises, by their files. */
const std::vector<GameVariant> &variants();

/**
 * The game found in `dir`, as the detection table knows it; where its movie
 * and its rules' library are others, the same game "(unknown release)"; and
 * an install, which has only the manual, said to be without its CD.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Whether an import takes a file of the CD or an install, by its path there
 * ('/' between folders, any case): what the game reads as it plays, its
 * icon and its manual. Left behind are Director's player, Macromedia's
 * Xtras, the installer and what it installs of other programs.
 */
bool takenByImport(const std::string &relative);

/**
 * The import of the game from `source`: its CD, a copy or an image of it,
 * an install, or a folder holding any of these. The manual comes out of the
 * CD's installer. Empty if no game is found there; `incomplete` asks for
 * the CD where only an install is.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` the files at `source`, as planImport finds them there,
 * that it lacks.
 * @return False, with why in `message`, if there's nothing of the game's to add.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * What the game in `dir` lacks of the files it can't be played to its end
 * without, as a sentence for the player; empty when it has them all.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Checks the same files: a known release's sizes, and that the movies,
 * casts, films and places read. Every one missing or damaged is named.
 */
Error verifyGameFiles(const std::filesystem::path &dir);

} // namespace reluva::director
