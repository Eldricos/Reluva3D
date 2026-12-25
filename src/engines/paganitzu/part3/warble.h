// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/sounds.h"

#include <random>
#include <vector>

namespace reluva::paganitzu::part3 {

/**
 * Part 3's sound of magic: notes so near to each other that they make a
 * noise, high ones and then low ones, or the other way round
 * (docs/engines/paganitzu/systems/sounds.md).
 */
std::vector<Beep> warble(bool highFirst, std::mt19937 &random);

} // namespace reluva::paganitzu::part3
