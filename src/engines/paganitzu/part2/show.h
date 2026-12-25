// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/part2/state.h"

#include <cstdint>
#include <functional>
#include <span>

namespace reluva::paganitzu::part2 {

/** What Part 2's rules have happen besides. */
class Show : public virtual PartShow {
public:
    /** The time, in ticks of the PC's clock, for the amulets, which go off by it. */
    virtual uint64_t tick() const { return 0; }

    /** All these cells have turned into something else at once. */
    virtual void cellsTurn(std::span<const int> /*cells*/) {}
    /** Al or a wraith has moved the lever in `cell`. */
    virtual void leverMoves(int /*cell*/) {}
    /** A burner has its flame in `cell`, upwards or downwards; and then no more. */
    ///@{
    virtual void burnerFlames(int /*cell*/, bool /*up*/) {}
    virtual void burnerGoesOut(int /*cell*/) {}
    ///@}

    /** The amulet lying in `cell` is about to go off, perhaps very soon. */
    virtual void amuletLies(int /*cell*/, bool /*soon*/) {}
    /** One went off under Al, whom nothing kills. */
    virtual void alWithstands() {}

    /** A crawler or a wraith is half way from `from` to its cell, and then there. */
    ///@{
    virtual void creatureSetsOff(const Creature & /*creature*/, int /*from*/) {}
    virtual void creatureArrives(const Creature & /*creature*/) {}
    ///@}
    virtual void crawlerWriggles(const Creature & /*crawler*/) {}
    virtual void alDies() {}

    /** Al finds the room's hint: its scene, and then the panel beside an empty room. */
    virtual void hintFound(int /*room*/) {}

    /** Room 6's wall closes. */
    virtual void wallCloses(int /*cell*/) {}
    /**
     * Room 15's walls slide shut, and Al's dream there, after which he's a
     * cell further left.
     * @param half What goes on in the room, a half step each time it's called; false once Al is dead.
     */
    ///@{
    virtual void wallsSlide() {}
    virtual void alDreams(const std::function<bool()> & /*half*/) {}
    ///@}
    /** Room 17's way out is another. */
    virtual void wayOutMoves() {}
};

} // namespace reluva::paganitzu::part2
