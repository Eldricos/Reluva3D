// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/show.h"
#include "engines/paganitzu/game/state.h"

#include <cstdint>
#include <random>

namespace reluva::paganitzu {

/** What came of a part of a pass. */
enum class Outcome {
    kGoesOn,
    kRoomStarts, ///< A room has started; the pass is over.
    kDied,       ///< The pass is over, and only deadHalf() goes on.
    kWon,        ///< Al has left the last room.
};

/** The steps Al takes, as the difference between two cells. */
///@{
constexpr int kStepUp = -kRoomColumns;
constexpr int kStepDown = kRoomColumns;
constexpr int kStepLeft = -1;
constexpr int kStepRight = 1;
///@}

/**
 * Part 1's rules: what each half step does to a State, told to a Show as
 * it happens (docs/engines/paganitzu/systems/). It knows nothing of time:
 * whoever calls it waits between the halves.
 */
class Rules {
public:
    /**
     * All must outlive it.
     * @param seed For what little is random: the wig's falling off.
     */
    Rules(State &state, const Rooms &rooms, Show &show, uint32_t seed);

    void startGame();
    void startRoom();
    /** Goes on with a saved game, just read into the state. */
    void resume();

    /**
     * A pass: its start, its two halves, and what follows them.
     * @param step What Al's to do if he's not half way: kStepUp and the like, or 0.
     */
    ///@{
    void beginPass();
    Outcome firstHalf(int step);
    Outcome secondHalf(int step);
    Outcome endPass();
    ///@}
    /** Whether Al's in the middle of a step, which he'll end whatever he's told. */
    bool alIsHalfWay() const { return _halfWay; }
    /** Two cells of the room's water move on; as often as whoever plays likes. */
    void flowWater();
    /** The creatures' half step while Al is dead. */
    void deadHalf();
    /** Al, dead or not, gives up a life and starts the room again; false when he has none left. */
    bool startAgain();
    /**
     * A code typed in the menu (docs/engines/paganitzu/systems/menu.md#codes).
     * @return kRoomStarts or kWon for a code that leads there; an unknown one does nothing.
     */
    Outcome enterCode(int code);

private:
    Outcome alTurn(int step);
    void setOff();
    void finishStep();
    bool pushBoulder(int from);
    void takeKey();
    void loseWig();
    Outcome leaveRoom();

    Outcome creaturesTurn();
    Outcome moveSpider(Creature &spider);
    void trapSpider(Creature &spider);
    Outcome watchFor(const Creature &snake);
    Outcome raiseSpear(Creature &spikes);
    void liftAl(Creature &spikes);
    void die(Death death);

    Outcome roomEvent();
    void readInscription(int message, int standsOn);
    bool usePads();
    void hint(int number);
    void hint(ProgramText text);
    Outcome wigRoom();
    void breakPipe();
    Outcome slidingWalls();
    void lightRoom();

    void addScore(int points);
    void countPoints(int points);
    void addLife();

    State &_state;
    const Rooms &_rooms;
    Show &_show;
    std::mt19937 _random;
    bool _halfWay = false;
    bool _speared = false; // Al hangs on a spear, and no other takes him
    bool _snakesLookRight = false;
    bool _unkillable = false; // by code 642
    int _worth = 1;           // 2 when code 822 doubles points
};

} // namespace reluva::paganitzu
