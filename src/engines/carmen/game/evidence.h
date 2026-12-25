// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/game/case.h"
#include "engines/carmen/game/dashboard.h"

namespace reluva::carmen {

/**
 * Lets the agent enter what's known of the thief, and compute whom it's
 * true of, which gives a warrant if that's one suspect alone.
 * @return The large button that was pressed instead of going back, or kNoButton.
 */
int useEvidence(Dashboard &dashboard, Case &theCase);

/** Lets the agent look through the files on the suspects, and gives the same. @param rank The agent's. */
int readDossiers(Dashboard &dashboard, int rank);

} // namespace reluva::carmen
