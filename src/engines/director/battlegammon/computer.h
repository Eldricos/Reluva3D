// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/battlegammon/board.h"

#include <cstdint>
#include <vector>

namespace reluva::director::battlegammon {

/** A number below `n`, or, once in 32,768, `n` itself, as the library draws them (0x10001561). */
int drawBelow(uint32_t &seed, int n);

/**
 * How the computer plays (docs/engines/director/games/battlegammon/systems/rules.md#the-computer): it judges
 * the board each play leaves in three ways, and takes one that comes high in those its level knows.
 */
///@{
/**
 * The first move of the play it picks. Now and then there's none, and it has to be asked again
 * (rules.md#more-than-20-plays).
 * @param level 1 to 3: Beginner, Intermediate, Advanced.
 * @param plays What it can do: one at least.
 */
Step choosePlay(int level, const Side &side, const std::vector<Play> &plays, uint32_t &seed);
/** Whether it offers to double the stake, before the dice are thrown. */
bool offersDouble(const Side &side);
/** Whether it takes the double that is offered. */
bool takesDouble(const Side &side);
///@}

} // namespace reluva::director::battlegammon
