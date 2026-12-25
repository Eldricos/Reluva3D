// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// CLIST.DAT: the champions list (docs/engines/wof/formats/clist.md).

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::wof {

/** A place in the list. */
struct Champion {
    std::string name; // at most kLongestChampion letters
    int visits = 0;   // the games they've won
    int32_t winnings = 0;
};

constexpr size_t kChampions = 10;
constexpr size_t kLongestChampion = 10;

/** Reads the list, the richest first. @return An error if it's cut short, or says it has more than ten. */
Error readChampions(std::span<const uint8_t> file, std::vector<Champion> &out);

/** The file for a list, of which only the first ten are kept. */
std::vector<uint8_t> writeChampions(std::span<const Champion> champions);

} // namespace reluva::wof
