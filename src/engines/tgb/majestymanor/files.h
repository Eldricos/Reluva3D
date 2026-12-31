// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tgb/detection.h"

#include <span>

namespace reluva::tgb::majestymanor {

/**
 * Every file of the English CD's that an import takes, for telling a
 * missing or damaged one. `reluva-tool tgb release` makes the list.
 */
std::span<const KnownFile> files();

} // namespace reluva::tgb::majestymanor
