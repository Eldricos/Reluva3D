// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::odyssey::kotor {

/**
 * The game from its CDs' files, as its setup installs them: from the folder
 * holding the first CD's data1.hdr (the CD, or a copy of its files), the
 * cabinet's group that holds the program and the key. The other CDs'
 * volumes are found beside it, or added with addToImport; until they all
 * are, the plan is incomplete. Empty if `source` isn't the game's first
 * CD. A CD's image isn't read yet
 * (docs/engines/odyssey/games/kotor/README.md).
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source);

/**
 * Adds another of the game's CDs (the CD, or a copy of its files) to a
 * plan made from the first.
 * @return False, with why in `message`, if `folder` holds none of the
 * cabinet's volumes still wanted.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &folder, std::string &message);

} // namespace reluva::odyssey::kotor
