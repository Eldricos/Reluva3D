// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/game/deductions.h"

#include <algorithm>
#include <utility>

namespace reluva::cluemd {

// 06f5:2374.
void Deductions::begin(const Match &match, int who) {
    for (int holder = 0; holder < kSuspects; ++holder)
        if (match.seats[size_t(holder)].cards.empty())
            _known[size_t(holder)].fill(Known::kHasNot);
    for (const uint8_t card : match.seats[size_t(who)].cards)
        has(who, card);
}

uint8_t Deductions::solutionFrom(int first, int count) const {
    for (int card = first; card < first + count; ++card)
        if (solution(uint8_t(card)))
            return uint8_t(card);
    return 0;
}

int Deductions::couldHave(uint8_t card) const {
    return int(std::ranges::count_if(_known, [card](const auto &of) { return of[card] == Known::kNothing; }));
}

// 06f5:0003.
bool Deductions::has(int holder, uint8_t card) {
    if (of(holder, card) == Known::kHas)
        return false;
    for (auto &known : _known)
        known[card] = Known::kHasNot;
    _known[size_t(holder)][card] = Known::kHas;
    return true;
}

bool Deductions::hasNot(int holder, uint8_t card) {
    return std::exchange(_known[size_t(holder)][card], Known::kHasNot) != Known::kHasNot;
}

// 06f5:01eb.
bool Deductions::workOut(const Match &match, const Hear &hear) {
    bool found = false;
    for (int i = kFirstRoomCard; i < kCards; ++i) {
        const auto card = uint8_t(i);
        int left = 0;
        int without = 0;
        for (int holder = 0; holder < kHolders; ++holder)
            if (of(holder, card) == Known::kHasNot)
                ++without;
            else
                left = holder;
        if (without != kHolders - 1 || of(left, card) == Known::kHas)
            continue;
        hear(left == kSolution ? News::kSolutionCardFound : News::kCardFound);
        found |= has(left, card);
    }
    found |= workOutHand(kSolution, kFirstRoomCard, kRooms, 1, hear);
    found |= workOutHand(kSolution, kFirstSuspectCard, kSuspects, 1, hear);
    found |= workOutHand(kSolution, kFirstWeaponCard, kWeapons, 1, hear);
    for (int who = 0; who < kSuspects; ++who)
        if (const int cards = int(match.seats[size_t(who)].cards.size()))
            found |= workOutHand(who, kFirstRoomCard, kCards - kFirstRoomCard, cards, hear);
    return found;
}

// What follows from how many of some cards a holder has (06f5:0090): the
// rest aren't theirs once that many are, and all that could be have to be if
// there are no more.
bool Deductions::workOutHand(int holder, int first, int count, int cards, const Hear &hear) {
    int theirs = 0;
    int open = 0;
    for (int card = first; card < first + count; ++card) {
        theirs += of(holder, uint8_t(card)) == Known::kHas;
        open += of(holder, uint8_t(card)) == Known::kNothing;
    }
    if (theirs != cards && theirs + open != cards)
        return false;
    for (int card = first; card < first + count; ++card)
        if (of(holder, uint8_t(card)) == Known::kNothing)
            theirs == cards ? hasNot(holder, uint8_t(card)) : has(holder, uint8_t(card));
    if (theirs == cards)
        hear(News::kAllCardsKnown);
    else
        hear(holder == kSolution ? News::kSolutionCardFound : News::kCardFound);
    return open > 0;
}

} // namespace reluva::cluemd
