// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/part3/state.h"

#include <span>

namespace reluva::paganitzu::part3 {

/** What Part 3's rules have happen besides. */
class Show : public virtual PartShow {
public:
    using PartShow::message;
    /** One of the game's numbered messages, until the player has read it. */
    virtual void message(int /*number*/) {}

    /** Al has taken a ball from the statue in `cell`. */
    virtual void ballTaken(int /*cell*/) {}
    /** His red ball has made floor of the ooze in `cell`. */
    virtual void oozeGoes(int /*cell*/) {}
    /** His blue one turns the one-way passage in `cell` round, which then shows again. */
    ///@{
    virtual void oneWayTurns(int /*cell*/) {}
    virtual void oneWayShows(const OneWay & /*passage*/) {}
    ///@}
    /** An empty statue is pushed, and breaks with those beside it. */
    ///@{
    virtual void statueMoves(int /*from*/, int /*to*/) {}
    virtual void statuesBreak(std::span<const int> /*cells*/) {}
    ///@}
    /** The way out's next picture: what its cell held till now. */
    virtual void doorMoves(int /*was*/) {}

    /** The curse makes a devil of Al, or takes it from him; and he is moved as one, away from `from`. */
    ///@{
    virtual void curseTurns() {}
    virtual void alJumps(int /*from*/) {}
    /** The devil's other picture, a half step after the last. */
    virtual void alFlickers() {}
    ///@}
    /** A worm pushes Al a cell on. */
    virtual void alShoved(int /*from*/) {}

    /** The state's world is another, or no longer another; the room starts next. */
    virtual void worldTurns() {}
    /** The room is all there, and Al not yet. */
    virtual void worldSettles() {}
    /** The other world's last gem is found. */
    virtual void worldWon() {}

    /** A worm or a devil is half way from `from` to its cell, and then there. */
    ///@{
    virtual void creatureSetsOff(const Creature & /*creature*/, int /*from*/) {}
    virtual void creatureArrives(const Creature & /*creature*/) {}
    ///@}
    virtual void wormWriggles(const Creature & /*worm*/) {}
    virtual void shooterMoves(int /*cell*/) {}
    /** One in `cell` hits Al, who then dies. */
    virtual void shooterFires(int /*cell*/) {}
    virtual void alDies() {}

    /** Room 13's walls vanish, one after another. */
    virtual void wallsVanish(std::span<const int> /*cells*/) {}
    /** Room 14's ooze runs out. */
    virtual void oozeDrains() {}
    /** Room 15's way out goes elsewhere. */
    virtual void doorHops(int /*from*/) {}
    /** Room 20's blocks go elsewhere: they fade out in one place and in at the other, in kBlockSteps. */
    ///@{
    static constexpr int kBlockSteps = 3;
    virtual void blocksMove(int /*step*/) {}
    ///@}
};

} // namespace reluva::paganitzu::part3
