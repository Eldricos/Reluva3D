// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/battlegammon/game.h"

#include "engines/director/battlegammon/computer.h"
#include "engines/director/battlegammon/places.h"

#include <algorithm>
#include <utility>

namespace reluva::director::battlegammon {

namespace {

constexpr int kMostByComputer = 6; // doublings; two people can go on
// The library has room for this many, and writes past its end in a longer game (0x100032df).
constexpr size_t kMostPositions = 1599;

/** What placed() is to the board shown (0x10007776). */
struct Placed {
    enum class Kind { kNothing, kOnePiece, kOther } kind = Kind::kNothing;
    Step step;
};

Placed compare(const Counts &before, const Counts &after) {
    const auto [left, came] = std::mismatch(before.begin(), before.end(), after.begin());
    if (left == before.end())
        return {};
    const auto [left2, came2] = std::mismatch(left + 1, before.end(), came + 1);
    if (left2 == before.end() || *left <= *came || *left2 >= *came2)
        return {Placed::Kind::kOther, {}};
    return {Placed::Kind::kOnePiece, {int(left - before.begin()), int(left2 - before.begin())}};
}

} // namespace

void Game::start(const std::array<GamePlayer, kPlayers> &players) {
    _players = players;
    for (GamePlayer &player : _players)
        player.score = 0;
    _whose = kBlack;
    begin();
}

// Whose turn it is and the scores stay: the last game's winner begins (0x10001a21).
void Game::begin() {
    _random = _seed();
    _history.clear();
    _isWon = false;
    _pointsWon = 0;
    _doublings = 0;
    _turnIsOver = false;
    _lastDoubler.reset();
    _hasDoubled = false;
    _isAsked = false;
    _givenUp = {};
    _turn.hits.clear();
    throwDice();
    // The first throw isn't shown falling.
    _isNewThrow = false;
    _board.setOpening();
    _turn.board = _board;
    sayWaiting();
    keep();
    show({});
}

void Game::resume(const std::array<GamePlayer, kPlayers> &players, std::vector<Position> history) {
    start(players);
    _players = players;
    _history = std::move(history);
    restore(_history.back());
    // A game saved after a victory has its points in the score.
    const Side side = _board.seenBy(kBlack);
    if (side.own[kBorneOff] == kPieces || side.others[kBar] == kPieces)
        _pointsWon = 1;
    show({});
}

void Game::throwDice() {
    // One in 16,384 throws of the library has a die that is a 7 (0x100015cb).
    const int first = std::min(drawBelow(_random, 6) + 1, 6);
    const int second = std::min(drawBelow(_random, 6) + 1, 6);
    _turn.dice.put(first, second);
    _thrown = _turn.dice.left();
    _isNewThrow = true;
}

void Game::sayWaiting() {
    const GamePlayer &player = _players[size_t(_whose)];
    _message = "Waiting for " + std::string(player.level != 0 ? "the " : "") + player.name + " to complete move";
}

void Game::keep() {
    if (_history.size() >= kMostPositions)
        _history.erase(_history.begin());
    _history.push_back(
        {_whose, _lastDoubler, _turn.board, _turnIsOver, _doublings, _turn.dice.left(), _thrown, _message});
}

void Game::restore(const Position &position) {
    _whose = position.turn;
    _lastDoubler = position.lastDoubler;
    _turnIsOver = position.turnIsOver;
    _doublings = position.doublings;
    _turn.dice.setLeft(position.left);
    _thrown = position.thrown;
    _board = position.board;
    _turn.board = position.board;
    _message = position.message;
}

bool Game::canUndo() const {
    if (_history.size() < 2)
        return false;
    const int whose = _history.back().turn;
    return !isComputer(whose) && _history[_history.size() - 2].turn == whose;
}

void Game::undo() {
    if (_isWon) {
        GamePlayer &winner = _players[size_t(_whose)];
        winner.score = std::max(winner.score - _pointsWon, 0);
        _pointsWon = 0;
        _isWon = false;
        _givenUp = {};
    }
    if (_history.size() > 1)
        _history.pop_back();
    restore(_history.back());
    show({});
}

void Game::next() {
    if (_turnIsOver) {
        show({});
        return;
    }
    _turn.hits.clear();
    const GamePlayer &player = _players[size_t(_whose)];
    const Placed placed = compare(_board.seenBy(_whose).own, _turn.board.seenBy(_whose).own);
    Step step;
    if (placed.kind == Placed::Kind::kOther) {
        _message = "Illegal move";
        _turn.board = _board;
    } else {
        sayWaiting();
        if (player.level != 0) {
            step = moveComputer();
        } else if (_turn.play(_whose, placed.step)) {
            step = placed.step;
        } else {
            if (placed.step.any())
                _message = "Illegal move";
            _turn.board = _board;
        }
    }
    if (_turn.plays(_whose).empty()) {
        _turnIsOver = true;
        _message = _turn.dice.areAllPlayed()
                       ? _players[size_t(otherThan(_whose))].name + " to move - click to roll dice"
                       : player.name + " cannot move - click to roll dice";
    }
    if (step.any())
        keep();
    show(step);
    _board = _turn.board;
}

// (0x100050ad)
Step Game::moveComputer() {
    _turn.board = _board;
    const std::vector<Play> plays = _turn.plays(_whose);
    if (plays.empty())
        return {};
    const Step step = choosePlay(_players[size_t(_whose)].level, _board.seenBy(_whose), plays, _random);
    if (!step.any() || !_turn.play(_whose, step))
        return {};
    _turn.board.move(_whose, step);
    return step;
}

void Game::changeTurn(bool onlyComputer) {
    if (_isWon) {
        begin();
        return;
    }
    if (!_turnIsOver || (onlyComputer && !isComputer(otherThan(_whose)))) {
        show({});
        return;
    }
    letComputersDouble();
    if (_isAsked) {
        show({});
        return;
    }
    _turnIsOver = false;
    _hasDoubled = false;
    if (!_givenUp[kBlack] && !_givenUp[kWhite])
        throwDice();
    _whose = otherThan(_whose);
    sayWaiting();
    if (_turn.plays(_whose).empty()) {
        _turnIsOver = true;
        _message = _players[size_t(_whose)].name + " cannot move - click to roll dice";
    }
    keep();
    show({});
}

// Either may offer before any throw, whoever's it is (0x10004472).
void Game::letComputersDouble() {
    for (const int who : {kBlack, kWhite}) {
        const int other = otherThan(who);
        if (!isComputer(who) || _doublings == kMostByComputer || _hasDoubled || _lastDoubler == who)
            continue;
        _isAsked = offersDouble(_turn.board.seenBy(who));
        if (!_isAsked)
            continue;
        _hasDoubled = true;
        _lastDoubler = who;
        if (!isComputer(other))
            continue;
        _isAsked = false;
        if (takesDouble(_turn.board.seenBy(other)))
            _doublings = std::min(_doublings + 1, kMostDoublings);
        else
            _givenUp[size_t(who)] = true;
    }
}

void Game::doubleStake(bool offers, bool takes) {
    if (offers && !_hasDoubled) {
        _hasDoubled = true;
        if (_lastDoubler)
            _lastDoubler = otherThan(*_lastDoubler);
        else if (!isComputer(otherThan(_whose)))
            _lastDoubler = otherThan(_whose);
        _isAsked = true;
        if (_lastDoubler && isComputer(otherThan(*_lastDoubler))) {
            _isAsked = false;
            if (takesDouble(_board.seenBy(otherThan(*_lastDoubler))))
                _doublings = std::min(_doublings + 1, kMostDoublings);
            else
                _givenUp[size_t(*_lastDoubler)] = true;
        }
        show({});
        return;
    }
    _isAsked = false;
    if (takes)
        _doublings = std::min(_doublings + 1, kMostDoublings);
    else if (_lastDoubler)
        _givenUp[size_t(*_lastDoubler)] = true;
    // A computer that offered goes on with its throw.
    if (_lastDoubler && isComputer(*_lastDoubler))
        changeTurn(false);
    else
        show({});
    _hasDoubled = false;
}

// (0x100024f1)
void Game::show(Step moved) {
    _shown = {};
    _shown.goesOn = isComputer(_whose) && !_turnIsOver;
    const bool isComputers = isComputer(_whose);
    score();
    _shown.turn = _whose;
    _shown.isWon = _isWon;
    _shown.goesOn = _shown.goesOn && !_isWon;
    _shown.cannotMove = _turnIsOver && !_turn.dice.areAllPlayed();
    _shown.isNewThrow = std::exchange(_isNewThrow, false);
    _shown.isAsked = _isAsked;
    _shown.lastDoubler = _lastDoubler;
    _shown.asker = asker();
    _shown.mayDouble = _shown.asker != 0 && !_hasDoubled;

    const Side side = _board.seenBy(_whose);
    const int other = otherThan(_whose);
    for (const int point : std::exchange(_turn.hits, {})) {
        const int barPlace = side.others[kBorneOff] + int(_shown.hits.size());
        _shown.hits.push_back({_board.piecesBefore(other, kBorneOff - point), barPlace, point != moved.to});
    }
    const int count = side.own[size_t(moved.from)];
    const int number = _board.piecesBefore(_whose, moved.from) + count - 1;
    _shown.moved = {{{number, moved.from, count - 1}, {number, moved.to, side.own[size_t(moved.to)]}}};
    _shown.isMoving = isComputers && moved.any();
}

/**
 * Who offers or could, if it is a person: whoever's turn it is to throw, and after the first double the two by
 * turns. The first time the scripts are told the other's number, which they don't use (0x100029c8).
 */
int Game::asker() const {
    if (!_turnIsOver)
        return 0;
    if (!_lastDoubler)
        return isComputer(otherThan(_whose)) ? 0 : _whose + 1;
    const int who = _hasDoubled ? *_lastDoubler : otherThan(*_lastDoubler);
    return isComputer(who) ? 0 : who + 1;
}

// (0x1000311f)
void Game::score() {
    for (const int who : {kBlack, kWhite}) {
        const Side winner = _turn.board.seenBy(who);
        const Side loser = _turn.board.seenBy(otherThan(who));
        int points = 0;
        const char *how = "";
        if (_givenUp[size_t(who)]) {
            points = 1;
        } else if (winner.own[kBorneOff] == kPieces) {
            points = 1;
            if (loser.own[kBorneOff] == 0) {
                points = 2;
                how = " with a gammon";
                if (!loser.isAllHome()) {
                    points = 4;
                    how = " with a backgammon";
                    if (loser.own[kBar] != 0) {
                        points = 8;
                        how = " with a triple";
                    }
                }
            }
        }
        if (points == 0)
            continue;
        GamePlayer &player = _players[size_t(who)];
        points <<= _doublings;
        // The library pays them again each time there's something to show (0x100032d3).
        if (_pointsWon == 0)
            player.score = std::min(player.score + points, kMostScore);
        _pointsWon = points;
        _isWon = true;
        _whose = who;
        _message =
            player.name + " wins" + how + "! Score " + std::to_string(points) + " point" + (points > 1 ? "s." : ".");
    }
}

} // namespace reluva::director::battlegammon
