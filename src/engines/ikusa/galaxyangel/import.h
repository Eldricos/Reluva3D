// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/**
 * Importing the game from its four CDs, as folders or images, all together
 * or one at a time, the first of them with the installer's header. Its
 * installer is never run (formats/files.md).
 */
std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source);
/** Adds what `source` has of the CDs the plan still needs; false, with why in `message`, if that's nothing. */
bool addToImport(ImportPlan &plan, const std::filesystem::path &source, std::string &message);
/** Which of the two sets of movies to copy. */
void chooseInImport(ImportPlan &plan, size_t option);

} // namespace reluva::ikusa::galaxyangel
