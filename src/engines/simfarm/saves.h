// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/engine.h"

#include <filesystem>
#include <vector>

namespace reluva::simfarm {

/** The farms saved in `folder`, for Continue Game: each one's id is its file's name. */
std::vector<SavedGameInfo> savedFarms(const std::filesystem::path &folder);

} // namespace reluva::simfarm
