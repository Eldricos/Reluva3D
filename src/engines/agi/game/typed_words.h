// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/agi/formats/words.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::agi {

/** What the player typed, as the scripts can ask about it. */
struct TypedWords {
    /** The words that count, and the group of each; the last may be one that isn't known, of group 0. */
    ///@{
    std::vector<std::string> texts;
    std::vector<uint16_t> groups;
    ///@}
    int unknown = 0; ///< Which word isn't known, from 1; 0 if they all are.
};

/** Finds the words of a line, up to the first that isn't known (0x18aa). */
TypedWords findWords(std::string_view line, const std::vector<Word> &known);

/** Whether the words typed are of these groups in turn: `said`. Group 1 is any word, 9999 any words to the end. */
bool said(const TypedWords &typed, const std::vector<uint16_t> &groups);

} // namespace reluva::agi
