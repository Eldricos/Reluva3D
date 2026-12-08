// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace reluva::storm3d {

/**
 * For the tools (engine-shot's -orders): a player's orders given by unit
 * and place rather than by clicks on the screen, each step begun when the
 * last is done. One step a line; `#` starts a comment:
 *
 *     at SECONDS                   once the mission's clock reads it
 *     wait SECONDS                 that long after the last step
 *     until near UNITS X Z R [N]   all of them within R of the point, or
 *                                  N of them
 *     until dead UNITS             none of them left
 *     until idle UNITS             none of them going anywhere
 *     until count UNITS N          at least N of them alive
 *     until cargo UNITS N          the freighters among them carrying N
 *     until variable NAME VALUE    a variable the scripts export
 *     select UNITS                 the player's own of them
 *     move X Z [formation]         the selection sent there
 *     attack UNIT                  the selection's target
 *     special WEAPON UNIT          the selection's special at a unit
 *     mine STATION                 the selected freighters work for it
 *     build ITEM [X Z]             the one selected builds it, a ship
 *                                  its station at the place
 *     produce UNITS ITEM           the stations' queues kept full of it,
 *                                  those named now and later; ITEM none
 *                                  stops it
 *     hunt UNITS [together]        each ship of the selection without a
 *                                  live target takes the nearest of them,
 *                                  from now on; with `together`, the one
 *                                  nearest the ships' middle, the same
 *                                  for all; UNITS none stops it
 *     dismiss                      the objectives box put away whenever
 *                                  it shows, from now on
 *     log TEXT                     written as the step is reached
 *
 * UNITS is a comma list of indexes, definitions ("fdestroy"), `ships`
 * (the player's that move), `selected` (the selection, as it is when
 * the step runs) and `slotN` (a player's), and the same after
 * `-` to leave them out: `ships,-fconst`. Where one unit is wanted
 * (UNIT, STATION), it's the live one named nearest the selection.
 */
struct OrderScript {
    struct Step {
        int line = 0; // in the file, for what's written of it
        std::vector<std::string> words;
    };
    std::vector<Step> steps;
    size_t next = 0;                              // the step being run
    double begunAt = -1;                          // seconds on the clock the step was reached; less than 0 not yet
    bool dismissing = false;                      // `dismiss` reached
    std::map<std::string, std::string> producing; // UNITS, item: `produce`'s
    std::vector<int> hunters;                     // `hunt`'s ships
    std::string hunted;                           // and the UNITS they go after
    bool together = false;                        // all on one quarry

    /** The steps of `text`, each checked for its words. */
    Error read(const std::string &text);
};

} // namespace reluva::storm3d
