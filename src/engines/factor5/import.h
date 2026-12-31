// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::factor5 {

/**
 * Rogue Squadron 3D as a folder to run it from
 * (docs/engines/factor5/games/rogue/README.md): the files its installer
 * copies, and in kCdData the two bundles the game reads from the CD.
 * @param source An install, with the CD's bundles if findCdData finds them
 *        for it; or the CD, a copy of it or its image (or the folder the
 *        image is in). Empty if it's none of them.
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source);

/**
 * Adds the CD's two bundles to an install's plan: `source` as for
 * planImport.
 * @return False, with why in `message`, if they aren't in `source` or the
 *         plan has them.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

} // namespace reluva::factor5
