// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::carmen {

/** The files the game keeps its agents in (docs/engines/carmen/formats/saves.md). */
///@{
constexpr const char *kRosterFile = "DETECTIV.DAT";
constexpr const char *kFameFile = "HALLFAME.DAT";
///@}

constexpr int kMostAgents = 24; ///< Of the roster, and of the Hall of Fame.
constexpr int kLongestName = 19;
constexpr int kRanks = 7;

/** One of Acme's agents. */
struct Agent {
    std::string name;
    uint8_t rank = 0;  ///< From 0 to 6.
    uint8_t cases = 0; ///< How many they've solved.
    uint8_t saved = 0; ///< Where their case is in the file of saved ones, from 1; 0 if they haven't one.

    /** The floor of Acme's building that they sign in on, from 2 to 5 (0444:0f52). */
    int floor() const { return 2 + (rank + 1) / 2; }
};

/** Whether two names are the same agent's: capitals don't matter (138d:1262). */
bool sameName(std::string_view a, std::string_view b);
/** Whether a name goes before another in the roster. */
bool nameBefore(std::string_view a, std::string_view b);

Error readRoster(std::span<const uint8_t> data, std::vector<Agent> &out);
std::vector<uint8_t> writeRoster(const std::vector<Agent> &agents);

/** The Hall of Fame holds names alone. */
///@{
Error readFame(std::span<const uint8_t> data, std::vector<std::string> &out);
std::vector<uint8_t> writeFame(const std::vector<std::string> &names);
///@}

} // namespace reluva::carmen
