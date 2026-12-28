// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/verify.h"

#include <filesystem>
#include <string_view>
#include <vector>

namespace reluva::unreal {

/** What the shared Unreal Engine 1 code needs to know about one game. */
struct GameInfo {
    const char *gameId;  // stable id stored in the config
    const char *name;    // shown to the user
    const char *iniName; // its settings in System/, which list where packages are (else Default.ini)
};

/** The games this engine knows, the unidentified "ue1" last. */
const std::vector<GameInfo> &games();
/** The game with that id, or nullptr. */
const GameInfo *findGame(std::string_view gameId);

/**
 * The games in a folder: known releases by their files, else any game
 * with the engine's own packages (System/Core.u and Engine.u) as an
 * unidentified Unreal Engine 1 game, so its data can still be looked at.
 */
std::vector<DetectedGame> detect(const char *engineId, const std::filesystem::path &dir);

/** Whether `dir` holds a release of `gameId` that detection knows by its signatures. */
bool knownRelease(const std::string &gameId, const std::filesystem::path &dir);

/**
 * A release's files (MetaEngine::officialFiles), named from the game's
 * top as its install has them; none for a game without a list.
 */
std::vector<FileSignature> officialFiles(std::string_view gameId);

/**
 * The files `gameId` is known by in `dir`, each named when it's missing or,
 * where the release lists a signature, doesn't match: a known release's as
 * detection lists them, else the engine's own packages, which every game
 * has. The Fallen's adds the files every install of it has besides its
 * packages.
 */
std::vector<FileCheck> releaseFiles(const std::string &gameId, const std::filesystem::path &dir);

} // namespace reluva::unreal
