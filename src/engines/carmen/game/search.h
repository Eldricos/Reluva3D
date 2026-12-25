// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/game/case.h"
#include "engines/carmen/game/dashboard.h"
#include "engines/carmen/game/screen.h"

namespace reluva::carmen {

/**
 * Asks one of a place's sources about the thief, and shows what comes of
 * it: a clue, a warning, a henchman or an accomplice; or nothing. It takes
 * the hours it costs. Not for a source that the thief is found by
 * (Case::finds).
 * @param scan The pictures of the scanner's ray.
 * @return The large button that was pressed instead of going back, or kNoButton.
 */
int search(Dashboard &dashboard, Case &theCase, Source source);

/** Shows the scanner's ray pass over the view. */
void scan(Dashboard &dashboard, const PictureBank &ray);

/** Takes hours off a case, and shows how many are left. */
void spend(Dashboard &dashboard, Case &theCase, int hours);

} // namespace reluva::carmen
