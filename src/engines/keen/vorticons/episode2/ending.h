// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::vorticons {
struct Game;
struct Level;
} // namespace reluva::keen::vorticons

namespace reluva::keen::vorticons::episode2 {

// Both start from black, and leave the last level they're in in `level`.

/** Episode 2's ending, once all the cities are saved. */
void showEnding(Game &game, Level &level);
/** The end of the earth, for whoever has lost or presses the Vorticons' button. */
void explodeEarth(Game &game, Level &level);

} // namespace reluva::keen::vorticons::episode2
