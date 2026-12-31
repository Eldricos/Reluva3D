// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/ikusa/galaxyangel/game_data.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::ikusa::galaxyangel {

/** What an entry holds as lines of text: a table or script whole, the rest by their measures and parts. */
std::vector<std::string> describe(const std::vector<uint8_t> &data);
/** What the lists say of one scene, movie or battle. */
///@{
std::vector<std::string> describe(const GameData &data, const GameData::Scene &scene);
std::vector<std::string> describe(const GameData &data, const GameData::Movie &movie);
std::vector<std::string> describe(const GameData &data, const GameData::Battle &battle);
///@}

/** Names after one another, with commas; "none" for none. */
std::string joined(const std::vector<std::string> &names);

} // namespace reluva::ikusa::galaxyangel
