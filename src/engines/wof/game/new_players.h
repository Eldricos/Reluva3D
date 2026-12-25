// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/wof/formats/champions.h"
#include "engines/wof/game/flow.h"
#include "engines/wof/game/panels.h"
#include "engines/wof/game/stage.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::wof {

/** Asks who plays, and gives the seats left over to the computer (docs/engines/wof/systems/playing.md). */
class NewPlayers {
public:
    /**
     * Both must outlive it.
     * @param champions Those a player can say they are, who are then taken off the list.
     */
    NewPlayers(Stage &stage, std::vector<Champion> &champions);

    /** Asks, puts the players in their seats, and goes on with `done`. */
    void start(Flow::Next done);

private:
    void askNext();
    void askChampion();
    void choose(uint32_t key);
    void askName();
    void type(uint32_t key);
    void seat(const Champion &person);
    void nameComputers();

    Stage &_stage;
    Flow &_flow;
    Panels _panels;
    std::vector<Champion> &_champions;
    Flow::Next _done;
    int _people = 0;
    int _seat = 0;        // the one asked
    int _chosen = 0;      // in the list
    std::string _letters; // of a name, as far as it's typed
};

} // namespace reluva::wof
