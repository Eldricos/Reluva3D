// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/game/agency.h"
#include "engines/carmen/game/dashboard.h"

namespace reluva::carmen {

/** Whether the encyclopedia question shows its answer: "0" if the player has the book and wants to look it up. */
constexpr const char *kEncyclopediaAnswers = "encyclopedia_answers";

/**
 * Counts a solved case for the agent signed in, and has the Chief say what
 * comes of it: a word, a new rank once they've passed its test, or the end
 * of their career (docs/engines/carmen/systems/career.md). An agent who
 * fails the test ends the game.
 * @param leader Whether they caught the gang's leader.
 * @param showAnswer Whether the test shows its answer.
 * @return False if they've retired, and so are signed out.
 */
bool reward(Dashboard &dashboard, Agency &agency, bool leader, bool showAnswer);

} // namespace reluva::carmen
