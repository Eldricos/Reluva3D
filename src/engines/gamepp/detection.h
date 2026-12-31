// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::gamepp {

/** The game's id, as detection and the launcher's config have it. */
inline constexpr const char *kGameId = "forcecommander";

/**
 * The files an install is recognised by. The first CD has the program and
 * the game's data, the second the speech, an install all three.
 */
///@{
inline constexpr const char *kProgram = "Resource/focom.exe";
inline constexpr const char *kMainArchive = "Resource/forcecommand/forcecommand.rpk";
inline constexpr const char *kSpeechArchive = "Resource/forcecommand/Voice Lines.rpk";
///@}

/**
 * The release of Force Commander whose files `files` finds: one known by
 * its files' hashes, else the game by its files' names as an unknown
 * release; none unless it's an install.
 */
std::vector<DetectedGame> detectGame(const std::string &engineId, const FileLookup &files);

/** Whether `dir` holds a release known by its files' hashes. */
bool knownRelease(const std::filesystem::path &dir);

/** The files the game in `dir` needs: its program and its two archives, which must be whole. */
std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir);

/**
 * What the game plays without if `files` is all there is of it: "cut
 * scenes", which its setup leaves on the CD, "music", which a minimum
 * install does, or both; empty when it has everything.
 */
std::string missingMedia(const FileLookup &files);

} // namespace reluva::gamepp
