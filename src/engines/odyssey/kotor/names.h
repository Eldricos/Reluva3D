// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Random names, made a letter at a time from an LTR file's odds, as the
// program makes them (docs/engines/odyssey/games/kotor/systems/names.md).

#include "engines/odyssey/formats/ltr.h"

#include <random>
#include <string>
#include <vector>

namespace reluva::odyssey::kotor {

/**
 * A name made from `letters` (0x709c60), its first letter a capital; made
 * again while it's one of `filter`, case ignored, as namefilter.2da's
 * words are (0x70a085). "" if five tries in a row can't end one.
 * @param longest The most letters it may have, 0 for no limit.
 */
std::string makeName(const LetterTable &letters, std::mt19937 &random, const std::vector<std::string> &filter,
                     int longest = 0);

} // namespace reluva::odyssey::kotor
