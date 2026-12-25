// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/desk.h"

namespace reluva::cluemd {

/** The board with the game on it (04b9:0370, docs/engines/cluemd/systems/playing.md). */
class BoardView {
public:
    /** Both have to outlive it. */
    BoardView(Desk &desk, const Match &match) : _desk(desk), _match(match) {}

    /** What's over the board's right side, besides the game. */
    ///@{
    bool showDice = false;    ///< The dice, and what's left of them.
    bool showSuggest = false; ///< The button to suggest, in a room.
    bool showDone = false;    ///< The button to end the turn, where the dice are.
    ///@}

    void draw();
    /** Draws what's left of the dice over whatever is there. */
    /** Draws the dice as they roll, 0 to 4, the last with its numbers still to come. */
    void drawRolling(int which);
    void drawNumbers();
    /** The place at a pixel, which may be one of the panels; -1 if there's none. */
    int placeAt(Point pixel) const;

    /** Shows the dice rolling. */
    Outcome roll();
    /** Shows whose turn it is, by their token going and coming back so many times. */
    Outcome flash(int times);

private:
    void piece(int number, int x, int y);
    /** Draws a token, or what's instead of one, at a position. */
    void token(int number, int position);
    void drawDice();

    Desk &_desk;
    const Match &_match;
};

} // namespace reluva::cluemd
