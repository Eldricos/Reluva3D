// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/game/game.h"

#include <algorithm>
#include <utility>

namespace reluva::familyfeud {

namespace {

constexpr int kExcuses = 3;

/** Dollars added up in 32 bits, as the original does: a list edited by hand can go over. */
int32_t sum(int32_t a, int32_t b) {
    return int32_t(uint32_t(a) + uint32_t(b));
}

} // namespace

// (0x500b)
size_t recordWinner(std::vector<Champion> &champions, const Champion &winner, std::optional<size_t> returning,
                    std::optional<size_t> loser) {
    if (loser) {
        champions.erase(champions.begin() + std::ptrdiff_t(*loser));
        if (returning && *loser < *returning)
            --*returning;
    }
    // The tenth gives way even to one that has won less.
    if (!returning && champions.size() < kMaxChampions)
        champions.emplace_back();
    champions[returning.value_or(champions.size() - 1)] = winner;
    std::stable_sort(champions.begin(), champions.end(),
                     [](const Champion &a, const Champion &b) { return a.winnings > b.winnings; });
    const auto place = std::find_if(champions.begin(), champions.end(), [&](const Champion &c) {
        return c.name == winner.name && c.winnings == winner.winnings;
    });
    return size_t(place - champions.begin());
}

Game::Game(QuestionSource source, const Program &program, Random &random, Records &records)
    : _source(std::move(source)), _program(program), _random(random), _records(records),
      _matcher(program.pairSwaps(), program.letterSwaps()) {
}

Error Game::start() {
    if (const Error err = drawQuestions(_source, false, _random, _records.asked, _questions))
        return err;
    _families = {};
    _number = 0;
    _round.emplace(_questions[0], 0);
    _fastMoney.reset();
    return Error::success();
}

void Game::setPlayers(int families) {
    _families[1].computer = families == 1;
}

bool Game::setName(int family, const std::string &name) {
    if (name.empty() || (family == 1 && name == _families[0].name))
        return false;
    _families[size_t(family)] = {name, false, 0, 0, std::nullopt};
    if (family == 0)
        nameComputer();
    return true;
}

bool Game::setChampion(int family, size_t place) {
    const Champion &champion = _records.champions[place];
    if (!setName(family, champion.name))
        return false;
    _families[size_t(family)].wonBefore = champion.winnings;
    _families[size_t(family)].champion = place;
    return true;
}

// (0x4f8c)
void Game::nameComputer() {
    if (!_families[1].computer)
        return;
    const auto &names = _program.computerNames();
    size_t name = size_t(_random.byClock(int(names.size())));
    if (names[name] == _families[0].name)
        name = (name + 1) % names.size();
    _families[1].name = names[name];
}

void Game::endRound() {
    int32_t &score = _families[size_t(_round->winner())].score;
    score = sum(score, _round->pot());
}

bool Game::nextRound() {
    if (++_number >= kRounds)
        return false;
    _round.emplace(_questions[size_t(_number)], _number);
    return true;
}

Error Game::drawFastMoney() {
    return drawQuestions(_source, true, _random, _records.asked, _questions);
}

void Game::startFastMoney() {
    if (_families[size_t(leader())].computer)
        _excuse = _random.next(kExcuses);
    else
        _fastMoney.emplace(_questions, _matcher, _random);
}

// (0x5aca)
int32_t Game::wonToday() const {
    const int32_t rounds = _families[size_t(leader())].score;
    if (!_fastMoney)
        return rounds;
    return sum(rounds, _fastMoney->points() + (_fastMoney->won() ? kFastMoneyPrize : 0));
}

int32_t Game::winnings() const {
    return sum(wonToday(), _families[size_t(leader())].wonBefore);
}

std::optional<size_t> Game::finish() {
    const Family &winner = _families[size_t(leader())];
    const Family &loser = _families[size_t(1 - leader())];
    std::vector<Champion> &champions = _records.champions;
    if (!winner.computer)
        return recordWinner(champions, {winner.name, winnings()}, winner.champion, loser.champion);
    if (loser.champion)
        champions.erase(champions.begin() + std::ptrdiff_t(*loser.champion));
    return std::nullopt;
}

} // namespace reluva::familyfeud
