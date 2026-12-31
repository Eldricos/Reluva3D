// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"

#include <filesystem>
#include <string>
#include <vector>

namespace reluva::lithtech {

/** The releases the engine recognises, by their files. */
const std::vector<GameVariant> &variants();

/**
 * The games found in `dir`, as the detection table knows them; or, where
 * its files are another release's, the game "(unknown release)".
 */
std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir);

} // namespace reluva::lithtech
