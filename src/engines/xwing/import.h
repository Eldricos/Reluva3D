// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::xwing {

/**
 * X-Wing Alliance as a folder to run it from
 * (docs/engines/xwing/games/xwa/README.md): the files its installer copies,
 * and in `cd1/` and `cd2/` those the game reads from each CD.
 * @param source CD 1, a copy of it or its image (a cue sheet or an .iso, or
 *        a folder of images: CD 2's is taken too); or an install, with the
 *        CDs findCds finds for it. Empty if it's none of them.
 */
std::vector<ImportPlan> planImport(const std::filesystem::path &source);

/**
 * Adds a CD the plan hasn't yet: `source` as for planImport.
 * @return False, with why in `message`, if there's none in `source`.
 */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);

} // namespace reluva::xwing
