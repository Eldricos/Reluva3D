// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/computers.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace reluva::cluemd {

namespace {

using Known = Deductions::Known;
using News = Deductions::News;

constexpr int kTooFar = 255;
constexpr int kRemarks = 8; // GameText::remarks

// For each level, when to play plainly: if a number up to 255 has any of
// these bits (ds:182a).
constexpr int kPlainly[] = {0xff, 0x0f, 0x00};

uint8_t roomCard(int place) {
    return uint8_t(place - Board::kFirstRoom + kFirstRoomCard);
}

} // namespace

// 097f:000f.
int distance(const Board &board, int a, int b) {
    if (a == b)
        return 0;
    if (!Board::isRoom(b))
        std::swap(a, b);
    if (!Board::isRoom(b)) {
        const int from = board.places[size_t(a)].position;
        const int to = board.places[size_t(b)].position;
        return std::abs(from % Board::kColumns - to % Board::kColumns) +
               std::abs(from / Board::kColumns - to / Board::kColumns);
    }
    int nearest = kTooFar;
    for (const int way : board.places[size_t(b)].ways) {
        if (way == a)
            return 1;
        if (!Board::isRoom(way)) {
            nearest = std::min(nearest, distance(board, a, way) + 1);
            continue;
        }
        for (const int beyond : board.places[size_t(way)].ways) // by the secret passage
            if (!Board::isRoom(beyond))
                nearest = std::min(nearest, distance(board, a, beyond) + 2);
    }
    return nearest;
}

Computers::Computers(const Board &board, const Match &match, Chance &chance, Levels levels)
    : _board(board), _match(match), _chance(chance), _levels(levels) {
}

void Computers::begin() {
    for (int who = 0; who < kSuspects; ++who) {
        if (!computerPlays(who))
            continue;
        _known[size_t(who)].begin(_match, who);
        workOut(who);
    }
    _news = News::kNone; // of their own cards they say nothing
}

bool Computers::computerPlays(int who) const {
    return isComputer(_match.seats[size_t(who)].kind);
}

void Computers::learn(const Theory &theory, const std::vector<Answer> &answers) {
    for (int who = 0; who < kSuspects; ++who)
        if (who != _match.current && computerPlays(who))
            learnFromOthers(who, theory, answers);
    if (!computerPlays(_match.current))
        return;

    // Who asked sees the cards themselves (06f5:0f8c).
    Deductions &known = _known[size_t(_match.current)];
    if (answers.empty()) {
        if (std::ranges::none_of(_match.seat().cards, [&](uint8_t card) { return theory.names(card); }))
            for (const uint8_t card : theory.cards())
                known.has(Deductions::kSolution, card);
    } else {
        for (const uint8_t card : theory.cards())
            if (const auto shown = std::ranges::find(answers, card, &Answer::shown); shown != answers.end())
                known.has(shown->who, card);
    }
}

// Who only watches sees who had a card, but not which (06f5:0431).
void Computers::learnFromOthers(int who, const Theory &theory, const std::vector<Answer> &answers) {
    Deductions &known = _known[size_t(who)];
    const std::array<uint8_t, 3> cards = theory.cards();
    const auto hasNone = [&](int holder) {
        bool found = false;
        for (const uint8_t card : cards)
            found |= known.hasNot(holder, card);
        return found;
    };
    // Whoever hasn't two of them has the third.
    const auto hasOne = [&](int holder) {
        bool found = false;
        for (const auto &[third, one, other] : {std::array{2, 0, 1}, {1, 0, 2}, {0, 1, 2}})
            if (known.of(holder, cards[size_t(one)]) == Known::kHasNot &&
                known.of(holder, cards[size_t(other)]) == Known::kHasNot)
                found |= known.has(holder, cards[size_t(third)]);
        return found;
    };
    // With three answers, each of them has just one, and nobody else any.
    const auto hasOnlyOne = [&](int holder) {
        bool found = hasOne(holder);
        for (const uint8_t card : cards)
            if (known.of(holder, card) == Known::kHas)
                for (const uint8_t other : cards)
                    if (other != card)
                        found |= known.hasNot(holder, other);
        return found;
    };

    std::array<bool, Deductions::kHolders> answered = {};
    for (const Answer &answer : answers)
        answered[size_t(answer.who)] = true;
    answered[Deductions::kSolution] = std::ranges::any_of(cards, [&](uint8_t card) { return known.solution(card); });

    const bool all = answers.size() == cards.size();
    const auto once = [&] {
        bool found = false;
        for (int holder = 0; holder < Deductions::kHolders; ++holder) {
            if (holder != Deductions::kSolution && _match.seats[size_t(holder)].cards.empty())
                continue;
            if (!all && (holder == Deductions::kSolution || holder == _match.current))
                continue;
            if (!answered[size_t(holder)])
                found |= hasNone(holder);
            else
                found |= all ? hasOnlyOne(holder) : hasOne(holder);
        }
        return found;
    };
    do {
        while (once()) {}
    } while (known.workOut(_match, [&](News news) { hear(who, news); }));
}

void Computers::workOut(int who) {
    while (_known[size_t(who)].workOut(_match, [&](News news) { hear(who, news); })) {}
}

// The best news is kept for whoever had it, and of two as good, either
// (0b7a:000d).
void Computers::hear(int who, News news) {
    if (!comment || news < _news || (news == _news && _chance.below(2)))
        return;
    _news = news;
    _newsFrom = who;
}

// 0b7a:0048.
std::optional<Computers::Comment> Computers::takeComment(int who) {
    if (!comment || _news == News::kNone || (who >= 0 && who != _newsFrom))
        return std::nullopt;
    _news = News::kNone;
    return Comment{_newsFrom, _chance.below(kRemarks)};
}

// 06f5:249c.
std::optional<Theory> Computers::accusation() const {
    const Theory theory = {mine().solutionFrom(kFirstRoomCard, kRooms),
                           mine().solutionFrom(kFirstSuspectCard, kSuspects),
                           mine().solutionFrom(kFirstWeaponCard, kWeapons)};
    if (!theory.room || !theory.suspect || !theory.weapon)
        return std::nullopt;
    return theory;
}

// 06f5:034c.
Computers::Worth Computers::worth(uint8_t card) const {
    if (mine().solution(card))
        return Worth::kSolution;
    if (mine().of(_match.current, card) == Known::kHas)
        return Worth::kOwn;
    int nothing = 0;
    for (int holder = 0; holder < Deductions::kHolders; ++holder) {
        if (mine().of(holder, card) == Known::kHas)
            return Worth::kAnothers;
        nothing += mine().of(holder, card) == Known::kNothing;
    }
    return nothing == Deductions::kHolders ? Worth::kNothingKnown : Worth::kOpen;
}

// Of the rooms the throw could reach: until they know the solution's, the one
// they know least of (097f:0583); then the one they know most of (097f:0664).
uint8_t Computers::destination() {
    const uint8_t solution = mine().solutionFrom(kFirstRoomCard, kRooms);
    const int here = _match.seat().place;
    // Once they know, the Cloak Room counts too, as if it were the first
    // suspect's card, which comes after the rooms'.
    const int end = Board::kFirstRoom + kRooms + (solution ? 1 : 0);
    int best = -1;
    for (int room = Board::kFirstRoom; room < end; ++room) {
        if (room == here || distance(_board, here, room) > _match.walk.steps())
            continue;
        if (best < 0 ||
            (solution ? worth(roomCard(room)) > worth(roomCard(best)) : worth(roomCard(room)) < worth(roomCard(best))))
            best = room;
    }
    if (best >= 0)
        return uint8_t(best);
    if (solution)
        return uint8_t(Board::kFirstRoom + solution - kFirstRoomCard);
    return uint8_t(Board::kFirstRoom + _chance.below(16) % (kRooms + 1));
}

// 06f5:2672.
std::optional<uint8_t> Computers::step(uint8_t destination) const {
    std::optional<uint8_t> best;
    int nearest = 0;
    for (const uint8_t place : _board.places[_match.walk.last()].ways) {
        if (_match.choice(place) != Match::Choice::kStep)
            continue;
        const int left = distance(_board, destination, place);
        if (!best || left < nearest) {
            best = place;
            nearest = left;
        }
    }
    return best;
}

// 06f5:211c.
std::optional<Theory> Computers::suggestion() {
    const int place = _match.seat().place;
    if (!Board::isRoom(place) || place == Board::kCloakRoom)
        return std::nullopt;
    Theory theory;
    theory.room = roomCard(place);
    if (mine().solutionFrom(kFirstRoomCard, kRooms) && !mine().solution(theory.room))
        return std::nullopt;

    bool knowsRooms = false;
    for (int card = kFirstRoomCard; card < kFirstRoomCard + kRooms; ++card)
        knowsRooms |= worth(uint8_t(card)) > Worth::kOpen;
    if (knowsRooms)
        chooseKnowingRooms(theory);
    else
        chooseKnowingNoRoom(theory);
    return theory;
}

// Whether they do without the finer choices this time.
bool Computers::playsPlainly() {
    const int level = _levels == Levels::kThree ? levelOf(_match.seat().kind) : 0;
    return (_chance.below(256) & kPlainly[level]) != 0;
}

std::vector<uint8_t> Computers::own(int first, int count) const {
    std::vector<uint8_t> out;
    for (int card = first; card < first + count; ++card)
        if (mine().of(_match.current, uint8_t(card)) == Known::kHas)
            out.push_back(uint8_t(card));
    return out;
}

uint8_t Computers::oneOf(const std::vector<uint8_t> &cards) {
    return cards[size_t(_chance.below(16)) % cards.size()];
}

// The one of the least worth, the first from one of them on.
uint8_t Computers::leastKnown(int first, int count, int from) const {
    auto best = uint8_t(first + from);
    for (int i = 0; i < count; ++i)
        if (const auto card = uint8_t(first + (from + i) % count); worth(card) < worth(best))
            best = card;
    return best;
}

uint8_t Computers::mostOpen(int first, int count) const {
    auto best = uint8_t(first);
    for (int card = first; card < first + count; ++card)
        if (mine().couldHave(uint8_t(card)) > mine().couldHave(best))
            best = uint8_t(card);
    return best;
}

uint8_t Computers::leastOpen(int first, int count) const {
    auto best = uint8_t(first);
    for (int card = first; card < first + count; ++card)
        if (mine().couldHave(uint8_t(card)) < mine().couldHave(best))
            best = uint8_t(card);
    return best;
}

// One that's still very open, to learn of it; or else mostly one of their
// own, so that others show something else.
uint8_t Computers::openOrOwn(int first, int count) {
    constexpr int kVeryOpen = 3;
    if (const uint8_t most = mostOpen(first, count); mine().couldHave(most) >= kVeryOpen)
        return most;
    const uint8_t least = leastOpen(first, count);
    if (_chance.below(4) == 0)
        return least;
    const std::vector<uint8_t> cards = own(first, count);
    return cards.empty() ? least : oneOf(cards);
}

// 06f5:13cb.
void Computers::chooseKnowingRooms(Theory &theory) {
    theory.suspect = leastKnown(kFirstSuspectCard, kSuspects, _chance.below(16) % kSuspects);
    theory.weapon = leastKnown(kFirstWeaponCard, kWeapons, _chance.below(kWeapons));
    if (playsPlainly())
        return;
    if (mine().solutionFrom(kFirstSuspectCard, kSuspects))
        theory.suspect = openOrOwn(kFirstSuspectCard, kSuspects);
    else if (mine().solutionFrom(kFirstWeaponCard, kWeapons))
        theory.weapon = openOrOwn(kFirstWeaponCard, kWeapons);
}

// 06f5:18ec. To learn of rooms, they name a suspect and a weapon that nobody
// will show: the solution's, or their own.
void Computers::chooseKnowingNoRoom(Theory &theory) {
    const auto solutionOrOwn = [this](int first, int count) {
        std::vector<uint8_t> cards = own(first, count);
        if (const uint8_t solution = mine().solutionFrom(first, count))
            cards.insert(cards.begin(), solution);
        return cards;
    };
    const bool suspect = mine().solutionFrom(kFirstSuspectCard, kSuspects) != 0;
    const bool weapon = mine().solutionFrom(kFirstWeaponCard, kWeapons) != 0;
    const bool neither = !suspect && !weapon;
    if (neither && playsPlainly()) {
        theory.suspect = leastOpen(kFirstSuspectCard, kSuspects);
        theory.weapon = leastOpen(kFirstWeaponCard, kWeapons);
        return;
    }
    if (suspect || neither)
        if (const std::vector<uint8_t> cards = solutionOrOwn(kFirstSuspectCard, kSuspects); !cards.empty())
            theory.suspect = oneOf(cards);
    if (weapon || neither)
        if (const std::vector<uint8_t> cards = solutionOrOwn(kFirstWeaponCard, kWeapons); !cards.empty())
            theory.weapon = oneOf(cards);
    if (neither && !theory.suspect)
        theory.suspect = mostOpen(kFirstSuspectCard, kSuspects);
    if (!theory.weapon)
        theory.weapon = openOrOwn(kFirstWeaponCard, kWeapons);
    if (!theory.suspect)
        theory.suspect = openOrOwn(kFirstSuspectCard, kSuspects);
}

// 06f5:11cc.
Computers::Secret Computers::snoop() {
    int whose = -1;
    int least = 0;
    for (int who = 0; who < kSuspects; ++who) {
        if (_match.seats[size_t(who)].cards.empty())
            continue;
        int known = 0;
        for (int card = kFirstRoomCard; card < kCards; ++card)
            known += int(mine().of(who, uint8_t(card)));
        if (whose < 0 || known < least) {
            whose = who;
            least = known;
        }
    }
    const std::vector<uint8_t> &cards = _match.seats[size_t(whose)].cards;
    return {whose, cards[size_t(_chance.below(256)) % cards.size()]};
}

void Computers::see(Secret secret) {
    _known[size_t(_match.current)].has(secret.whose, secret.card);
    think();
}

} // namespace reluva::cluemd
