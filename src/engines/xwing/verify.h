// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/verify.h"

#include <filesystem>
#include <vector>

namespace reluva::xwing {

/**
 * Checks for *Verify Game Files* that X-Wing Alliance's install in `dir`
 * has every model, picture and mission its own lists name, and that every
 * file Reluva can read, there and on the CDs copied into it, is whole.
 */
std::vector<FileCheck> contentChecks(const std::filesystem::path &dir);

} // namespace reluva::xwing
