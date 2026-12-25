// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/program.h"
#include "engines/paganitzu/game/part_state.h"

namespace reluva::paganitzu {

/** The sounds, by their numbers in the parts' programs (docs/engines/paganitzu/systems/sounds.md). */
enum class SoundEffect {
    kGem = 1,
    kStep = 2,
    kPush = 3,
    kFanfare = 4,
    kLever = 5, ///< Part 2's, as kAmulet and kPutDown are.
    kBreak = 6,
    kShot = 7, ///< Part 3's.
    kSplash = 8,
    kAmulet = 9,
    kDoorOpens = 10,
    kStop = 11,
    kSlide = 12,
    kPutDown = 14,
    kThud = 15,
    kCount = 16,
    kKey = 17,
    kDying = 18,
};

/**
 * What every part's rules have happen, for whoever draws and plays it: each
 * is called once the state has changed, and may take its time, as the
 * original does. None does anything here, for playing without a screen.
 */
class PartShow {
public:
    virtual ~PartShow() = default;

    virtual void sound(SoundEffect /*effect*/) {}
    /** The score, lives, bonus, keys, room number or what Al carries changed. */
    virtual void panelChanged() {}

    /** The room gives way to the next, whose cells the state now has. */
    virtual void roomVanishes() {}
    virtual void cellAppears(int /*cell*/) {}
    virtual void alAppears() {}
    /** The whole room is to be drawn again as it stands. */
    virtual void roomChanged() {}

    /** The water or lava moves on in two cells, if there still is any. */
    virtual void flows(int /*first*/, int /*second*/) {}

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

    /** A text of the program's, until the player has read it. */
    virtual void message(ProgramText /*text*/) {}
    /** The last of the messages has been read, and the room shows again. */
    virtual void messagesEnd() {}
};

} // namespace reluva::paganitzu
