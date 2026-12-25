// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/match.h"
#include "engines/cluemd/ui/desk.h"

namespace reluva::cluemd {

/** A player's notes (09f5:0075), to read and mark, until [ Exit ] or something ends the turn. */
Outcome showNotes(Desk &desk, Seat &seat);

} // namespace reluva::cluemd
