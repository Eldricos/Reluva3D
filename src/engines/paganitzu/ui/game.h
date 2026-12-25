// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/engine.h"
#include "engines/paganitzu/game/rules.h"
#include "engines/paganitzu/game/saved_game.h"
#include "engines/paganitzu/game/score_table.h"
#include "engines/paganitzu/game/state.h"
#include "engines/paganitzu/render/artwork.h"
#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"
#include "engines/paganitzu/ui/menu.h"
#include "engines/paganitzu/ui/scene.h"
#include "engines/paganitzu/ui/stage.h"

#include <cstdint>

namespace reluva::paganitzu {

/**
 * Part 1 from its title to its ending: the play's passes and their halves,
 * and the keys that do more than move Al
 * (docs/engines/paganitzu/systems/game-loop.md).
 */
class Game {
public:
    /** The system, the target and the pictures must outlive it. */
    Game(System &system, const GameTarget &target, const Artwork &art, uint32_t seed);

    /** Plays till the player leaves: from the story on, or the saved game the target asks for. */
    Error run();

private:
    /** What the player's commands at the start of a half come to. */
    enum class Asked {
        kNothing,
        kWait,    ///< Al does nothing this half.
        kNewPass, ///< Another room, or another game.
        kEnd,     ///< Back to the title.
    };

    bool visitTitle();
    void startGame();
    Asked readCommands();
    Asked openMenu();
    Asked startAgain();
    void pause();
    bool playPass();
    bool goesOn(Outcome outcome);
    bool playDead();

    const GameTarget &_target;
    SaveSlots _slots;
    ScoreTable _scores;
    State _state;
    Painter _painter;
    Console _console;
    Stage _stage;
    Rules _rules;
    Menu _menu;
    Scene _scene;
    bool _isWon = false;
};

} // namespace reluva::paganitzu
