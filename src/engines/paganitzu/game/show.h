// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/program.h"
#include "engines/paganitzu/game/state.h"

namespace reluva::paganitzu {

/** Part 1's sounds, by their numbers in its program (docs/engines/paganitzu/systems/sounds.md). */
enum class SoundEffect {
    kGem = 1,
    kStep = 2,
    kPush = 3,
    kFanfare = 4,
    kBreak = 6,
    kSplash = 8,
    kDoorOpens = 10,
    kStop = 11,
    kSlide = 12,
    kThud = 15,
    kCount = 16,
    kKey = 17,
    kDying = 18,
};

/** What kills Al. */
enum class Death { kSpider, kSnake, kSpear, kWall };

/**
 * What Rules has happen, for whoever draws and plays it: each is called
 * once the state has changed, and may take its time, as the original does.
 * None does anything here, for playing without a screen.
 */
class Show {
public:
    virtual ~Show() = default;

    virtual void sound(SoundEffect /*effect*/) {}
    /** The score, lives, bonus, keys or room number changed. */
    virtual void panelChanged() {}

    /** The room gives way to the next, whose cells the state now has. */
    virtual void roomVanishes() {}
    virtual void cellAppears(int /*cell*/) {}
    /** The creatures have taken one of the half steps they take before Al comes. */
    virtual void roomWarmsUp() {}
    virtual void alAppears() {}
    /** A cell, or the whole room, is to be drawn again as it stands. */
    ///@{
    virtual void cellChanged(int /*cell*/) {}
    virtual void roomChanged() {}
    ///@}

    /** The water moves on in two cells, if there still is any. */
    virtual void waterFlows(int /*first*/, int /*second*/) {}

    /** Al is half way from `from` to his cell, and then there. */
    ///@{
    virtual void alSetsOff(int /*from*/) {}
    virtual void alArrives() {}
    ///@}
    virtual void wallBreaks(int /*cell*/) {}
    /** `from` is where Al goes, the boulder a cell further. */
    ///@{
    virtual void boulderMoves(int /*from*/, int /*to*/) {}
    virtual void boulderSinks(int /*from*/, int /*to*/) {}
    ///@}
    virtual void doorOpens() {}
    virtual void padMovesAl(int /*from*/) {}
    /** Al's wig comes off and lands in `cell`; and, in room 14, he looks back at it. */
    ///@{
    virtual void wigFlies(int /*cell*/) {}
    virtual void alLooksBack() {}
    ///@}
    /** Al stands in the open door. */
    virtual void alLeaves() {}
    /** Al is gone from `cell`. */
    virtual void alVanishes(int /*cell*/) {}
    /** Points about to go into the score, how many are left each time some have, and none. */
    ///@{
    virtual void pointsWon(int /*points*/) {}
    virtual void pointsLeft(int /*points*/) {}
    virtual void pointsCounted() {}
    ///@}
    virtual void lifeWon() {}

    /** The creatures are about to take their turn. */
    virtual void creaturesTurn() {}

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

    /** A message by its number, or a text of the program's, until the player has read it. */
    ///@{
    virtual void message(int /*number*/) {}
    virtual void message(ProgramText /*text*/) {}
    ///@}
    /** The same, but in the middle of the room. */
    virtual void messageInMiddle(int /*number*/) {}
    /** The last of the messages has been read, and the room shows again. */
    virtual void messagesEnd() {}
    /** An inscription, over the whole room, and then until the player has read it. */
    ///@{
    virtual void inscriptionFound(int /*number*/) {}
    virtual void inscriptionRead() {}
    ///@}
};

} // namespace reluva::paganitzu
