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

/** The words that change with the game, such as a country's name, by the number texts call them by. */
using Names = std::map<uint8_t, std::string>;

/**
 * A text in full: the dictionary's pieces of words put in, and the names,
 * which can be shortened too. One that isn't there is left out.
 */
std::string writeOut(std::string_view text, const TextList &dictionary, const Names &names = {});

/** A text of the program's with words put in, in order, where it has "%s" or "%d". */
std::string fillIn(std::string_view text, std::initializer_list<std::string_view> words);

} // namespace reluva::carmen
