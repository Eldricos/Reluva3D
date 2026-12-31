// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::legochess {

/** The game's id, as detection and the launcher's config have it. */
inline constexpr const char *kGameId = "legochess";

/**
 * LEGO Chess in `dir`: a release known by its files' hashes, else the game
 * by its files' names, as an unknown release. An install that left the
 * three archives on the CD is found too (missingParts says so).
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir);

/** Whether `dir` holds a release known by its files' hashes. */
bool knownRelease(const std::filesystem::path &dir);

/**
 * The game in `source`, in a folder directly in it, or on a CD image there:
 * an install, the CD (its installer's archives unpacked), or both together.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/** Adds what `plan` lacks from another part of the game. See MetaEngine::addToImport. */
bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message);

/** Why the game can't start from `dir`; empty when it can. See MetaEngine::missingParts. */
std::string missingParts(const std::filesystem::path &dir);

/** What the game in `dir` plays without; empty for nothing. See MetaEngine::missingContent. */
std::string missingContent(const std::filesystem::path &dir);

/** The files the game in `dir` needs, and those of its films that are there. */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

} // namespace reluva::legochess
