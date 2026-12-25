// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/computers.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/game/saved_game.h"
#include "engines/cluemd/ui/board_view.h"
#include "engines/cluemd/ui/desk.h"

#include <cstdint>

namespace reluva::cluemd {

/** A match being played: everyone's turns, one after another (04b9:0793). */
class MatchScreen {
public:
    /** All of them have to outlive it. */
    MatchScreen(Desk &desk, Match &match, Chance &chance, Levels levels);
    ~MatchScreen();
    MatchScreen(const MatchScreen &) = delete;
    MatchScreen &operator=(const MatchScreen &) = delete;

    /** Plays until the murder is solved, or nobody is left to (kGoOn), or the player wants something else. */
    ///@{
    Outcome run();
    /** The same, for a match that was saved: `game` is it. */
    Outcome resume(const SavedGame &game);
    ///@}

    /** What the computer players know, for tools to look at. */
    const Computers &computers() const { return _computers; }

private:
    Outcome playOn();
    Outcome turn();
    Outcome move();
    /** Lets the player choose the way on, until they're done. */
    Outcome chooseWay();
    /** Walks the way chosen, as far as anything on it lets them. */
    Outcome walkOn();
    /** Lets them suggest, or be done without, in the room they're in: come into, or `called` to. */
    Outcome offerSuggestion(bool called);
    Outcome suggest();
    /** Has the others answer a suggestion. */
    Outcome answer(const Theory &theory);
    Outcome accuse();
    /** Shows that something can't be chosen. */
    Outcome refuse() { return _view.flash(4); }
    Outcome waitForDone();
    /** Whether they'd rather stop behind whoever is in the way of the last step. */
    bool stopsBehind();
    void solved();

    /** What a computer player does by itself. */
    ///@{
    bool computersTurn() const { return isComputer(_match.seat().kind); }
    Outcome planWay();
    Outcome computerSuggests(bool called);
    void computerSnoops();
    bool computerAccuses();
    ///@}

    Outcome play(Command command);
    /** Says something that starts with a player's name. */
    void sayOf(int who, Message rest);
    /** Says what whose turn it is suggests, or accuses. */
    void sayTheory(Message does, const Theory &theory);
    /** Says what a computer player thinks, if any does; or, given who, only if they do. */
    void sayComment(int who = -1);
    void updateComments() { _computers.comment = _desk.menus().ticked(Command::kComments); }
    bool fast() { return _desk.menus().ticked(Command::kFastGame); }

    Desk &_desk;
    Match &_match;
    Chance &_chance;
    Computers _computers;
    const GameText &_text;
    BoardView _view;
    TurnPart _part = TurnPart::kAll; ///< What's left of this turn, should it be saved now.
};

} // namespace reluva::cluemd
