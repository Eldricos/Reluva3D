// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::ishell {

/** The releases the engine recognises, by their files. */
const std::vector<GameVariant> &variants();

/**
 * The game found in `dir`, as the detection table knows it; or, where its
 * program and documents are others, the same game "(unknown release)".
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/**
 * Whether a file of an install or a CD, by its path there ('/' between
 * folders, any case), is left behind by an import: installers, their logs,
 * and the marks the CDs are told by.
 */
bool skippedByImport(const std::string &relative);

/**
 * The import of the game from `source`: an install, a CD (or a copy or
 * image of one), or a folder holding any of these. CD 1's installer is
 * unpacked for what no CD has as it is. Empty if no game is found there;
 * `incomplete` names the CDs still to add.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Which of its CDs' files the game in `dir` lacks, as a sentence for the
 * player; empty when it has them all. An install left most on them.
 */
std::string missingParts(const std::filesystem::path &dir);

/**
 * Checks the files the game can't do without: the release's two, its
 * documents and moves, which must read, and its scenes. Every one missing
 * or damaged is named.
 */
Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir);

/**
 * Adds to `plan` the files at `source`, as planImport finds them there,
 * that it lacks.
 * @return False, with why in `message`, if there's nothing of the game's to add.
 */
bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message);

} // namespace reluva::ishell
