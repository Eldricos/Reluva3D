// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <initializer_list>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::carmen {

/** A list of strings as a resource holds it, each still to be written out (docs/engines/carmen/formats/text.md). */
struct TextList {
    int count = 0;                    // how many there are to choose from
    std::vector<std::string> strings; // all there are: more than the count in some lists, fewer in the dictionary
};

Error readTexts(std::span<const uint8_t> data, TextList &out);

/** The numbers that texts call words by which change with the game. */
///@{
constexpr uint8_t kThiefPronoun = 1; ///< "He" at a sentence's start, "he", "his", "him" and "man", or a woman's.
constexpr int kThiefPronouns = 5;
constexpr uint8_t kAgentName = 6;
constexpr uint8_t kAgentRank = 7;
constexpr uint8_t kThiefName = 8;
constexpr uint8_t kSceneName = 9; ///< The country that something was stolen from.
constexpr uint8_t kTreasureName = 10;
constexpr uint8_t kPlaceName = 11; ///< The country the agent is in.
///@}

/** Those words, by their numbers. */
using Names = std::map<uint8_t, std::string>;

/**
 * A text in full: the dictionary's pieces of words put in, and the names,
 * which can be shortened too. One that isn't there is left out.
 */
std::string writeOut(std::string_view text, const TextList &dictionary, const Names &names = {});

/** A text of the program's with words put in, in order, where it has "%s" or "%d". */
std::string fillIn(std::string_view text, std::initializer_list<std::string_view> words);

} // namespace reluva::carmen
