// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::galaxy {
struct Game;
} // namespace reluva::keen::galaxy

namespace reluva::keen::galaxy::episode4 {

/** What's said in windows over the level: each waits for keys. */
///@{
/** A princess's hint, which depends on the level. */
void hearPrincess(Game &game);
/** One in the level with the janitor, who isn't of the council. */
void meetJanitor(Game &game);
/** The thanks of a council member, and Keen's answer, which depends on how many he has rescued. */
void thankKeen(Game &game);
void refuseSwimming(Game &game);
void findWetsuit(Game &game);
/** Once no lives are left. */
void sayGameOver(Game &game);
///@}

} // namespace reluva::keen::galaxy::episode4
