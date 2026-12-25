// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/part1/state.h"

namespace reluva::paganitzu::part1 {

/** What kills Al. */
enum class Death { kSpider, kSnake, kSpear, kWall };

/** What Part 1's rules have happen besides. */
class Show : public virtual PartShow {
public:
    /** The creatures have taken one of the half steps they take before Al comes. */
    virtual void roomWarmsUp() {}
    virtual void padMovesAl(int /*from*/) {}
    /** Al's wig comes off and lands in `cell`; and, in room 14, he looks back at it. */
    ///@{
    virtual void wigFlies(int /*cell*/) {}
    virtual void alLooksBack() {}
    ///@}

    /** A spider is half way from `from` to its cell, and then there. */
    ///@{
    virtual void spiderSetsOff(const Creature & /*spider*/, int /*from*/) {}
    virtual void spiderArrives(const Creature & /*spider*/) {}
    ///@}
    /** A gem comes of a trapped spider, in its cell or next to it. */
    virtual void gemAppears(int /*cell*/) {}
    virtual void snakeSways(int /*cell*/, bool /*looksRight*/) {}
    virtual void snakeSpits(int /*cell*/, bool /*looksRight*/) {}
    /** A spear's point has come to `cell`, its shaft below. */
    virtual void spearRises(int /*cell*/) {}
    /** Al is carried up from `from` on a spear. */
    virtual void spearLiftsAl(int /*from*/) {}
    virtual void alDies(Death /*death*/) {}

    /** Room 15's pipe breaks, and its water drains away. */
    virtual void pipeBreaks() {}
    /** Room 16's walls: one that crushes Al, to where he is, and all of them as they open. */
    ///@{
    virtual void wallCrushesAl() {}
    virtual void wallsOpen() {}
    ///@}

    /** A message by its number, until the player has read it. */
    ///@{
    using PartShow::message;
    virtual void message(int /*number*/) {}
    ///@}
    /** The same, but in the middle of the room. */
    virtual void messageInMiddle(int /*number*/) {}
    /** An inscription, over the whole room, and then until the player has read it. */
    ///@{
    virtual void inscriptionFound(int /*number*/) {}
    virtual void inscriptionRead() {}
    ///@}
};

} // namespace reluva::paganitzu::part1
