// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/rules.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace reluva::wof {

namespace {

bool isLetter(char c) {
    return c >= 'A' && c <= 'Z';
}

} // namespace

bool isVowel(char letter) {
    return std::string_view("AEIOU").find(letter) != std::string_view::npos;
}

Round::Round(Rows rows, Players &players, int first) : _rows(std::move(rows)), _players(players), _current(first) {
    for (Player &player : _players)
        player.score = 0;
    for (const std::string &row : _rows) {
        for (const char c : row) {
            _vowels += isVowel(c);
            _consonants += isLetter(c) && !isVowel(c);
        }
    }
    _letters = hidden();
}

bool Round::isShown(int column, int row) const {
    return !isUncalled(_rows[size_t(row)][size_t(column)]);
}

int Round::call(char letter) {
    std::erase(_uncalled, letter);
    int count = 0;
    for (const std::string &row : _rows)
        count += int(std::count(row.begin(), row.end(), letter));
    (isVowel(letter) ? _vowels : _consonants) -= count;
    return count;
}

void Round::solve() {
    Player &winner = mine();
    winner.score = std::max(winner.score, kLeastWin);
    winner.total += winner.score;
    _solved = true;
}

} // namespace reluva::wof
