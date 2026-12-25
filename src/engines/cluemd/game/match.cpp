// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/match.h"

#include <algorithm>

namespace reluva::cluemd {

Match::Match(const Board &board, const Players &players, Chance &chance) : _board(&board) {
    for (size_t i = 0; i < seats.size(); ++i) {
        seats[i].kind = players[i].kind;
        seats[i].name = players[i].name;
        seats[i].out = players[i].kind == PlayerKind::kNeutral;
        seats[i].notes.fill(kNoMark);
    }
    deal(chance);
}

// Whoever is next after a suspect drawn from all ten (04b9:0793).
void Match::begin(Chance &chance) {
    current = chance.below(kSuspects);
    next();
}

// 0392:029c. Cards are drawn from the whole pack until one is left in it,
// which with the original's random numbers matters: each is a draw.
void Match::deal(Chance &chance) {
    std::array<bool, kCards> gone = {true}; // no card is the back
    const auto take = [&](int card) {
        gone[size_t(card)] = true;
        return uint8_t(card);
    };
    _solution.room = take(kFirstRoomCard + chance.below(kRooms));
    _solution.suspect = take(kFirstSuspectCard + chance.below(kSuspects));
    _solution.weapon = take(kFirstWeaponCard + chance.below(kWeapons));

    size_t to = size_t(chance.below(kSuspects));
    while (std::ranges::count(gone, false)) {
        to = (to + 1) % seats.size();
        if (seats[to].out)
            continue;
        int card = chance.below(kCards);
        while (gone[size_t(card)])
            card = chance.below(kCards);
        seats[to].cards.push_back(take(card));
        seats[to].mark(uint8_t(card), kOwnMark);
    }
}

int Match::standingAt(int place) const {
    const auto found = std::ranges::find(seats, place, &Seat::place);
    return found == seats.end() ? -1 : int(found - seats.begin());
}

// 04b9:0453. Others can be passed, but the last step can't be to where one is.
bool Match::open(int place) const {
    return !walk.passes(uint8_t(place)) && (walk.dice().total() != 1 || Board::isRoom(place) || standingAt(place) < 0);
}

Match::Choice Match::choice(int place) const {
    if (place == walk.last())
        return walk.pending() ? Choice::kBack : Choice::kNotThere;
    const std::vector<uint8_t> &ways = _board->places[walk.last()].ways;
    if (std::ranges::find(ways, place) == ways.end() || !open(place))
        return Choice::kNotThere;
    return walk.dice().total() ? Choice::kStep : Choice::kNothing;
}

// 04b9:053a, as is inTheWay().
bool Match::stuck() const {
    return std::ranges::none_of(_board->places[seat().place].ways, [this](int place) { return open(place); });
}

int Match::inTheWay() const {
    if (walk.dice().total() == 1)
        for (const int place : _board->places[seat().place].ways)
            if (const int who = Board::isRoom(place) ? -1 : standingAt(place); who >= 0)
                return who;
    return -1;
}

bool Match::alone() const {
    return std::ranges::count(seats, seat().place, &Seat::place) == 1;
}

bool Match::canStop() const {
    return Board::isRoom(walk.last()) || standingAt(walk.last()) < 0;
}

std::vector<Answer> Match::answers(const Theory &theory) const {
    std::vector<Answer> out;
    for (int who = 0; who < kSuspects; ++who) {
        if (who == current)
            continue;
        Answer answer{who, {}, 0};
        for (const uint8_t card : seats[size_t(who)].cards)
            if (theory.names(card))
                answer.cards.push_back(card);
        if (answer.cards.empty())
            continue;
        answer.shown = answer.cards.front();
        out.push_back(std::move(answer));
    }
    return out;
}

void Match::call(const Theory &theory) {
    Seat &suspect = seats.at(size_t(theory.suspect - kFirstSuspectCard));
    const auto room = uint8_t(Board::kFirstRoom + theory.room - kFirstRoomCard);
    if (suspect.place == room)
        return;
    suspect.place = room;
    suspect.called = true;
}

bool Match::over() const {
    return std::ranges::all_of(seats, &Seat::out);
}

void Match::next() {
    do {
        current = (current + 1) % kSuspects;
    } while (seat().out);
    walk.begin(seat().place, {});
}

std::string nameOf(const GameText &text, const Match &match, int who) {
    const std::string &name = match.seats[size_t(who)].name;
    return text.suspects[size_t(who)] + (name.empty() ? "" : " (" + name + ")");
}

} // namespace reluva::cluemd
