// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::gamepp {

/**
 * The game from `source`: an install, a CD, a copy of one, or the folder
 * with one or both CDs' images (cue sheets or .iso files), or an image
 * itself. The import is laid out as an install, with the cut scenes setup
 * leaves on the CD in its Resource/Movies
 * (docs/engines/gamepp/systems/game-files.md). Incomplete until it has
 * what each CD alone has; empty if there's nothing of the game.
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);

/**
 * Adds the other CD, or an install, to a plan, from any `source` planImport
 * takes; or the 1.1 update's files, from its FocomUpdate1_1.exe.
 * @return False, with why in `message`, if there's nothing of the game in
 * `source`, or nothing the plan hasn't got.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

/**
 * What the game in `dir` plays without, and how to add it, as a sentence
 * for the player; empty when it has everything.
 */
std::string missingContent(const std::filesystem::path &dir);

} // namespace reluva::gamepp
