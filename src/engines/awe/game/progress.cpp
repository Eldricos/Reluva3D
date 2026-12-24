// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/game/progress.h"

#include "engines/awe/game/conditions.h"
#include "engines/awe/game/story.h"

#include <algorithm>

namespace reluva::awe {

std::vector<std::string> factNames(const std::vector<ProgressFact> &facts) {
    std::vector<std::string> names;
    for (const ProgressFact &fact : facts)
        names.push_back(fact.name);
    return names;
}

std::optional<int64_t> factValue(const std::vector<ProgressFact> &facts, const GameState &state,
                                 const std::string &name) {
    for (const ProgressFact &fact : facts)
        if (fact.name == name)
            return fact.value(state);
    return std::nullopt;
}

bool tagged(const GameState &state, const char *tag) {
    return state.tags.count(tag) != 0;
}

int64_t tagNumber(const GameState &state, const char *tag) {
    const auto it = state.tags.find(tag);
    return it == state.tags.end() ? 0 : it->second;
}

int64_t countTagged(const GameState &state, std::initializer_list<const char *> tags) {
    return std::count_if(tags.begin(), tags.end(), [&](const char *tag) { return tagged(state, tag); });
}

int64_t actNumber(const GameState &state) {
    int major = 0;
    int minor = 0;
    return parseActName(state.act, major, minor) ? major * 10 + minor : 0;
}

} // namespace reluva::awe
