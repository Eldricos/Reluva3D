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

Letters::Letters(Rows rows) : _rows(std::move(rows)) {
    for (const std::string &row : _rows) {
        for (const char c : row) {
            _vowels += isVowel(c);
            _consonants += isLetter(c) && !isVowel(c);
        }
    }
    _letters = hidden();
}

bool Letters::isShown(int column, int row) const {
    return !isUncalled(_rows[size_t(row)][size_t(column)]);
}

int Letters::call(char letter) {
    std::erase(_uncalled, letter);
    int count = 0;
    for (const std::string &row : _rows)
        count += int(std::count(row.begin(), row.end(), letter));
    (isVowel(letter) ? _vowels : _consonants) -= count;
    return count;
}

Round::Round(Rows rows, Players &players, int first) : Letters(std::move(rows)), _players(players), _current(first) {
    for (Player &player : _players)
        player.score = 0;
}

void Round::solve() {
    Player &winner = mine();
    winner.score = std::max(winner.score, kLeastWin);
    winner.total += winner.score;
    _solved = true;
}

std::optional<int> winnerOf(const Players &players) {
    std::optional<int> winner;
    int most = -1;
    for (int seat = 0; seat < int(players.size()); ++seat) {
        const int total = players[size_t(seat)].total;
        if (total >= most)
            winner = total > most ? std::optional(seat) : std::nullopt;
        most = std::max(most, total);
    }
    return winner;
}

Champion champion(const Player &player) {
    return {player.name, player.visits + 1, player.winnings + player.total};
}

bool addChampion(std::vector<Champion> &list, Champion champion) {
    const auto at = std::find_if(list.begin(), list.end(),
                                 [&](const Champion &other) { return other.winnings <= champion.winnings; });
    if (at == list.end() && list.size() >= kChampions)
        return false;
    list.insert(at, std::move(champion));
    list.resize(std::min(list.size(), kChampions));
    return true;
}

} // namespace reluva::wof
