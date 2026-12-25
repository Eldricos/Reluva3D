// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/board_view.h"
#include "engines/cluemd/ui/desk.h"

#include <cstdint>

namespace reluva::cluemd {

/** A match being played: everyone's turns, one after another (04b9:0793). */
class MatchScreen {
public:
    /** All of them have to outlive it. */
    MatchScreen(Desk &desk, Match &match, Chance &chance);
    ~MatchScreen();
    MatchScreen(const MatchScreen &) = delete;
    MatchScreen &operator=(const MatchScreen &) = delete;

    /** Plays until the murder is solved, or nobody is left to (kGoOn), or the player wants something else. */
    Outcome run();

private:
    Outcome turn();
    Outcome move();
    /** Lets the player choose the way on, until they're done. */
    Outcome chooseWay();
    /** Walks the way chosen, as far as anything on it lets them. */
    Outcome walkOn();
    /** Lets them suggest, or be done without, in the room they're in. */
    Outcome offerSuggestion();
    Outcome suggest();
    Outcome accuse();
    /** Shows that something can't be chosen. */
    Outcome refuse() { return _view.flash(4); }
    Outcome waitForDone();
    /** Whether they'd rather stop behind whoever is in the way of the last step. */
    bool stopsBehind();
    void solved();

    Outcome play(Command command);
    /** Says something that starts with a player's name. */
    void sayOf(int who, Message rest);
    bool fast() { return _desk.menus().ticked(Command::kFastGame); }

    Desk &_desk;
    Match &_match;
    Chance &_chance;
    const GameText &_text;
    BoardView _view;
};

} // namespace reluva::cluemd
