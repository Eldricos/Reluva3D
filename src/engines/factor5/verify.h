// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/verify.h"

#include <filesystem>
#include <vector>

namespace reluva::factor5 {

/**
 * The files Rogue Squadron 3D needs besides its program, each checked for
 * being whole by the sizes it gives itself
 * (docs/engines/factor5/games/rogue/formats/): the install's, and the CD's
 * two bundles where they're in `dir`.
 */
std::vector<FileCheck> dataChecks(const std::filesystem::path &dir);

} // namespace reluva::factor5
