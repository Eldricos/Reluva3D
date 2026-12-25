// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/rooms.h"
#include "engines/paganitzu/game/part_rules.h"
#include "engines/paganitzu/part2/show.h"
#include "engines/paganitzu/part2/state.h"

#include <cstdint>
#include <optional>

namespace reluva::paganitzu::part2 {

/** Part 2's rules: its amulets, levers and burners, its creatures, and its rooms' own events. */
class Rules : public PartRules {
public:
    /** All must outlive it. */
    Rules(State &state, const Rooms &rooms, Show &show);

    void resume() override;
    bool useThing() override;
    bool playsOnDead() const override { return true; }

protected:
    void prepareGame() override;
    void prepareRoom() override;
    void placeThing(int cell, int what) override;
    Outcome meet(int cell, int what) override;
    bool hasCreature(int cell) const override;
    void sinkBoulder(int from, int to) override;
    Outcome creaturesTurn() override;
    Outcome roomEvent() override;

private:
    void addCreature(int cell, Creature::Kind kind, int way = 0, int side = 0);
    bool moveLever(int cell);

    Outcome move(Creature &creature);
    bool turn(Creature &creature);
    void setsOff(Creature &creature);
    void dragTail(const Creature &crawler);
    Outcome burn(const Creature &burner);
    Outcome amuletTurn();
    Outcome goOff();
    Outcome die();

    bool findHint();
    void leversOfRoom6();
    void leversOfRoom15();
    void leversOfRoom16();
    void spreadBoulders();
    void turnAll(int from, int to);

    State &_state;
    Show &_show;
    std::optional<uint64_t> _amuletPutAt; // unknown after a saved game: long ago
    int _wraithsCarried = 0;              // in amulets, by Al or already lying
};

} // namespace reluva::paganitzu::part2
