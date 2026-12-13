// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/awe/euts/script.h"

#include "common/fs.h"
#include "engines/awe/game/conditions.h"

#include <cstdlib>

namespace reluva::awe::euts {

bool verb(GameState &state, const std::vector<std::string> &words, std::string &then) {
    if (words.empty() || fs::toLower(words[0]) != "shuffle")
        return false;
    // (0x409c40) Each part tested as "talk <conversation> <letter + i>" (heard); then
    // the C library's rand() modulo n until a part not heard, or once if
    // all were.
    const std::string conversation = words.size() > 1 ? words[1] : std::string();
    const char first = words.size() > 2 && !words[2].empty() ? words[2][0] : 'a';
    const int n = words.size() > 3 ? std::atoi(words[3].c_str()) : 0;
    if (n <= 0)
        return true;
    std::vector<bool> heard(static_cast<size_t>(n));
    bool all = true;
    for (int i = 0; i < n; i++) {
        heard[size_t(i)] = testCondition("talk " + conversation + " " + std::string(1, char(first + i)), state);
        all &= heard[size_t(i)];
    }
    int pick = std::rand() % n;
    while (!all && heard[size_t(pick)])
        pick = std::rand() % n;
    then = "talk " + conversation + " " + std::string(1, char(first + pick));
    return true;
}

bool condition(const GameState &state, const std::vector<std::string> &words, bool &holds) {
    if (words.empty() || words[0] != "eventsleft")
        return false;
    // The number read from the whole word, so 0 after a '<' or '>', as
    // the game reads it; the one use is "eventsleft 1".
    const std::string a = words.size() > 1 ? words[1] : std::string();
    const int n = std::atoi(a.c_str());
    const int left = state.eventsLeft ? state.eventsLeft() : -1;
    holds = !a.empty() && a[0] == '<' ? left < n : !a.empty() && a[0] == '>' ? left > n : left == n;
    return true;
}

} // namespace reluva::awe::euts
