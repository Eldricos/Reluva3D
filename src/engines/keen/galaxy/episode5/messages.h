// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::keen::galaxy {
struct Game;
} // namespace reluva::keen::galaxy

namespace reluva::keen::galaxy::episode5 {

/** What Keen says once a machine's fuses are broken, which depends on the level. */
void sayFused(Game &game, int level);
/** The end of the galaxy, once no lives are left. */
void blowUpGalaxy(Game &game);

} // namespace reluva::keen::galaxy::episode5
