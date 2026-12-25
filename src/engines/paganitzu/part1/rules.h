// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/part_rules.h"
#include "engines/paganitzu/part1/show.h"
#include "engines/paganitzu/part1/state.h"

#include <cstdint>
#include <random>

namespace reluva::paganitzu::part1 {

/** Part 1's rules: its water, wig and pads, its creatures, and its rooms' own events. */
class Rules : public PartRules {
public:
    /**
     * All must outlive it.
     * @param seed For what little is random: the wig's falling off.
     */
    Rules(State &state, const Rooms &rooms, Show &show, uint32_t seed);

    void resume() override;

protected:
    void prepareGame() override;
    void prepareRoom() override;
    void placeThing(int cell, int what) override;
    void warmUp() override;
    void leaveThingsBehind() override;
    void leaveLastRoom() override;
    Outcome meet(int cell, int what) override;
    bool hasCreature(int cell) const override;
    void sinkBoulder(int from, int to) override;
    Outcome creaturesTurn() override;
    Outcome roomEvent() override;
    void setOff() override;

private:
    Creature &addCreature(int cell, Creature::Kind kind);
    Outcome moveSpider(Creature &spider);
    void trapSpider(Creature &spider);
    Outcome watchFor(const Creature &snake);
    Outcome raiseSpear(Creature &spikes);
    void liftAl(Creature &spikes);
    void die(Death death);

    void readInscription(int message, int standsOn);
    bool usePads();
    using PartRules::hint;
    void hint(int number);
    Outcome wigRoom();
    void breakPipe();
    Outcome slidingWalls();
    void lightRoom();

    State &_state;
    Show &_show;
    std::mt19937 _random;
    bool _speared = false; // Al hangs on a spear, and no other takes him
    bool _snakesLookRight = false;
};

} // namespace reluva::paganitzu::part1
