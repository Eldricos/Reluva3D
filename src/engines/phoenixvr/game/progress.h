// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reluva::phoenixvr {

class Game;

/**
 * What achievements are judged by, read from the levels' variables: what each fact is and where it comes
 * from is in docs/engines/phoenixvr/games/shmummy/systems/achievements.md.
 */
///@{
std::vector<std::string> progressFacts();
/** Nothing for one the level played doesn't have: each level's variables are its own. */
std::optional<int64_t> progressFact(const Game &game, const std::string &name);
///@}

} // namespace reluva::phoenixvr
