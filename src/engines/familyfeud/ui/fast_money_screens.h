// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/game.h"
#include "engines/familyfeud/ui/stage.h"

#include <cstddef>
#include <string>
#include <vector>

namespace reluva::familyfeud {

/**
 * Fast Money on the screen: one member's five answers typed and then shown,
 * and the other's (docs/engines/familyfeud/systems/screens.md).
 */
class FastMoneyScreens {
public:
    /** Both have to outlive it, and `game`'s Fast Money has to have started. */
    FastMoneyScreens(Stage &stage, Game &game);

    /** Plays it to its end, or till the player leaves. */
    void play();

private:
    void introduce(int player);
    void answer();
    void reveal();

    Stage &_stage;
    Screen &_screen;
    Game &_game;
    FastMoney &_fastMoney;
    std::vector<FastMoney::Shown> _first; // the first member's answers, shown again beside the second's
};

} // namespace reluva::familyfeud
