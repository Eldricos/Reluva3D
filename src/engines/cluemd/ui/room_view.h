// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/desk.h"

#include <cstdint>

namespace reluva::cluemd {

/** Shows a suspect walk into a room from another place, on the board twice as large (0ad1:0051). */
void showEntrance(Desk &desk, int suspect, uint8_t room, uint8_t from);

/** Shows the murder as it was done (0ad1:0267). */
void showMurder(Desk &desk, const Theory &solution);

} // namespace reluva::cluemd
