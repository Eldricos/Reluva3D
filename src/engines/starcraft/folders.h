// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace reluva::starcraft {

/**
 * The folder with the CD's INSTALL.EXE, which the game reads its campaigns,
 * music and movies from: the target's `cdpath` setting (relative to the
 * install if not absolute), or else the `cd` folder in the install, where
 * the import puts it. Empty if it isn't there.
 */
std::filesystem::path findCd(const std::filesystem::path &install, const std::map<std::string, std::string> &settings);

/** Why the game in `install` can't be played without its CD's file, for the player; "" when it's there. */
std::string missingCd(const std::filesystem::path &install, const std::map<std::string, std::string> &settings);

/** The games in a folder. */
using Detect = std::function<std::vector<DetectedGame>(const std::filesystem::path &)>;

/**
 * The import of the game installed in `source` or in a folder directly in
 * it: its files, and the CD's INSTALL.EXE when the CD, a copy or its image
 * is in one of those folders. From the CD alone, a plan that waits for the
 * installed game.
 * @param game What the plan is for until the install's release is known.
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source, const DetectedGame &game, const Detect &detect);

/** Adds what the plan waits for: the installed game, or the CD's file from the CD, a copy of it or its image. */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, const Detect &detect, std::string &message);

} // namespace reluva::starcraft
