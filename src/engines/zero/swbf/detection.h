// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::zero::swbf {

/** Star Wars Battlefront's game id, and its name. */
///@{
constexpr const char *kGameId = "swbf";
constexpr const char *kName = "Star Wars Battlefront";
///@}

/** The releases recognised, by their files. */
const std::vector<GameVariant> &variants();

/**
 * The game installed in `dir`, as the detection table knows it; or, where
 * its program is another, the same game "(unknown release)".
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * The import of the game from `source`: an install, its first CD (or a copy
 * or an image of it), or a folder holding any of these. Empty if neither is
 * there; `incomplete` names the CDs still to add.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds to `plan` what `source` has that it lacks: another CD, by the same
 * rules as planImport.
 * @return False, with why in `message`, if there's nothing of the game's to add.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * Which data files the install in `dir` lacks, as a sentence for the
 * player; empty when they are all there.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Checks the program and every data file: against the release's sizes and
 * MD5s where the program is a known release's, else that each reads to its
 * end. Every one missing or damaged is named.
 */
Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir);

} // namespace reluva::zero::swbf
