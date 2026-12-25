// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/wof/game/answer.h"
#include "engines/wof/game/chance.h"
#include "engines/wof/game/flow.h"
#include "engines/wof/game/player.h"
#include "engines/wof/game/screen.h"
#include "engines/wof/game_data.h"

#include <utility>

namespace reluva::wof {

/** What all the parts of the game share. */
struct Stage {
    /** `given` must outlive it. */
    Stage(const GameData &given, Sounds sounds)
        : data(given), screen(given), flow(screen, given.program, std::move(sounds)) {}

    const GameData &data;
    Screen screen;
    Chance chance;
    Players players;
    Flow flow;
    const Answer *answer = nullptr; // a person's, while it's asked for
};

} // namespace reluva::wof
