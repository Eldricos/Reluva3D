// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

namespace reluva::awe {

struct GameState;

/** Something of the player's progress achievements are judged by. */
struct ProgressFact {
    std::string name;
    int64_t (*value)(const GameState &state); ///< read only from what a saved game keeps
};

/** The names of `facts`. */
std::vector<std::string> factNames(const std::vector<ProgressFact> &facts);

/** The value of the one of `facts` called `name`; nothing if there's none. */
std::optional<int64_t> factValue(const std::vector<ProgressFact> &facts, const GameState &state,
                                 const std::string &name);

/** What the games' facts are made of. */
///@{
bool tagged(const GameState &state, const char *tag);
int64_t tagNumber(const GameState &state, const char *tag); ///< 0 without the tag
int64_t countTagged(const GameState &state, std::initializer_list<const char *> tags);
int64_t actNumber(const GameState &state); ///< 52 for act 5B; 0 before the first
///@}

} // namespace reluva::awe
