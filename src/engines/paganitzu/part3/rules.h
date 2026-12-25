// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/part_rules.h"
#include "engines/paganitzu/part3/show.h"
#include "engines/paganitzu/part3/state.h"

#include <cstdint>
#include <initializer_list>
#include <random>

namespace reluva::paganitzu::part3 {

/** Part 3's rules: its statues and balls, its other world and curse, its creatures, and its rooms' own events. */
class Rules : public PartRules {
public:
    /**
     * All must outlive it.
     * @param seed For what's random: the curse, and where rooms 15 and 20 move things.
     */
    Rules(State &state, const Rooms &rooms, Show &show, uint32_t seed);

    void resume() override;
    bool startAgain() override;
    bool playsOnDead() const override { return true; }

protected:
    void prepareGame() override;
    void prepareRoom() override;
    void placeThing(int cell, int what) override;
    void warmUp() override;
    void leaveThingsBehind() override;
    bool isOpenDoor(int what) const override { return thing::isOpenDoor(what); }
    Outcome meet(int cell, int what) override;
    bool pushBoulder(int from) override;
    bool hasCreature(int cell) const override;
    Outcome alTurn(int step) override;
    void closeAlsCell() override;
    Outcome creaturesTurn() override;
    Outcome roomEvent() override;

private:
    void addStatue(int cell);
    void addRunner(int cell, int number);
    Outcome takeGem();
    void turnOneWay(int cell);
    void takeBall(int cell, bool isRed);
    void pushStatue(int from);
    void breakStatues(int cell);
    void wakeSleeper();

    Outcome enterOtherWorld();
    Outcome leaveOtherWorld();
    Outcome winOtherWorld();

    void turnCurse(Curse curse);
    void curseTurn();
    void jump();

    void openOneWays();
    void moveDoor();
    Outcome move(Creature &creature);
    bool turn(Creature &creature);
    void setsOff(Creature &creature);
    void dragTail(const Creature &worm);
    void shoveAl(const Creature &worm);
    Outcome shoot(const Creature &shooter);
    bool hasInSight(const Creature &shooter) const;
    Outcome die();

    void tell(std::initializer_list<int> messages);
    void room13();
    void room14();
    void room15();
    Outcome room20();
    void placeBlocks();
    int randomFloor(int from, bool orOneWay);

    State &_state;
    const Rooms &_rooms;
    Show &_show;
    std::mt19937 _random;
    int _shove = 0;       // the way a worm has just pushed Al, against which he can't go
    int _blockPasses = 0; // since room 20's blocks last moved
};

} // namespace reluva::paganitzu::part3
