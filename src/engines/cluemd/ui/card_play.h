// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/chance.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/desk.h"

#include <string>
#include <vector>

// What a player does with the cards in their turn, each on screens of its
// own (docs/engines/cluemd/systems/playing.md).

namespace reluva::cluemd {

/** A suspect as the game names them: with the name of who plays them, if they typed one. */
std::string nameOf(const GameText &text, const Match &match, int who);

/** Asks for a suspect and a weapon, to suggest for the room `theory` has. */
Outcome chooseSuggestion(Desk &desk, Theory &theory);
/** Asks for a suspect, a room and a weapon, to accuse. */
Outcome chooseAccusation(Desk &desk, Theory &theory);

/** Lets those who'd rather reply by hand choose the card they show. */
Outcome chooseReplies(Desk &desk, const Match &match, std::vector<Answer> &answers);
/** Shows whose turn it is the cards that answer a suggestion. */
Outcome showAnswers(Desk &desk, Match &match, const std::vector<Answer> &answers);

/** Lets whose turn it is look at one card of someone else's. */
Outcome snoop(Desk &desk, Match &match, Chance &chance);

/** Lets them look at their own. */
Outcome showOwnCards(Desk &desk, const Seat &seat);

} // namespace reluva::cluemd
