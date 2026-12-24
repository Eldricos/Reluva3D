// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/awe/game/conditions.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::awe::motoe {

/**
 * Every fact achievements are judged by, by name
 * (docs/engines/awe/games/motoe/systems/achievements.md).
 */
std::vector<std::string> progressFacts();

/** A fact's value in `state`, all of them read from what a saved game keeps; nothing if it isn't a fact. */
std::optional<int64_t> progressFact(const GameState &state, const std::string &name);

} // namespace reluva::awe::motoe
