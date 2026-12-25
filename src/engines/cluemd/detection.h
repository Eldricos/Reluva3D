// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising the game's folder and checking its files:
// docs/engines/cluemd/formats/files.md.

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::cluemd {

constexpr const char *kGameId = "cluemd";
constexpr const char *kTitle = "Clue: Master Detective";
/** The game for EGA, which holds its text and its board. */
constexpr const char *kProgram = "EGACLUE.EXE";
/** The same for CGA. */
constexpr const char *kCgaProgram = "CGACLUE.EXE";

/** Whether `dir` holds a release that's been checked, by its program. */
bool isKnownRelease(const std::filesystem::path &dir);

/** The game in `dir`: a known release, or "(unknown release)" by its files' names alone; none if it isn't there. */
std::vector<DetectedGame> detectGame(const std::filesystem::path &dir);

/**
 * Checks each file Reluva reads. A known release's must be the same to
 * the last byte. Another's must be as long as the game needs them.
 */
Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir);

} // namespace reluva::cluemd
