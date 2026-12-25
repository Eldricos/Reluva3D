// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/match.h"

#include <array>
#include <cstdint>
#include <functional>

namespace reluva::cluemd {

/**
 * What one computer player knows of where the cards are, and works out from
 * it (docs/engines/cluemd/systems/computers.md).
 */
class Deductions {
public:
    /** What they know of a holder and a card, in the original's numbers: snooping adds them up. */
    enum class Known : uint8_t { kNothing, kHasNot, kHas };
    /** Those a card can be with: the suspects, then the solution. */
    ///@{
    static constexpr int kSolution = kSuspects;
    static constexpr int kHolders = kSuspects + 1;
    ///@}

    /** A thing worth saying they've worked out; the higher, the better. */
    enum class News : uint8_t { kNone, kAllCardsKnown, kCardFound, kSolutionCardFound };
    /** Hears of each as it's worked out. */
    using Hear = std::function<void(News)>;

    /** What they know as the game starts: their own cards, and who has none. */
    void begin(const Match &match, int who);

    /** What they knew, when a saved game goes on. */
    void remember(int holder, uint8_t card, Known known) { _known[size_t(holder)][card] = known; }

    Known of(int holder, uint8_t card) const { return _known[size_t(holder)][card]; }
    bool solution(uint8_t card) const { return of(kSolution, card) == Known::kHas; }
    /** A card of the solution from `first` on, of `count`; 0 if it isn't known. */
    uint8_t solutionFrom(int first, int count) const;
    /** How many could still have a card, for all they know. */
    int couldHave(uint8_t card) const;

    /** Notes who has a card, and so who hasn't; whether that's new. */
    bool has(int holder, uint8_t card);
    /** Notes that someone hasn't a card; whether that's new. */
    bool hasNot(int holder, uint8_t card);
    /** Goes once through all they know for what follows from it; whether anything did. */
    bool workOut(const Match &match, const Hear &hear);

private:
    bool workOutHand(int holder, int first, int count, int cards, const Hear &hear);

    std::array<std::array<Known, kCards>, kHolders> _known = {};
};

} // namespace reluva::cluemd
