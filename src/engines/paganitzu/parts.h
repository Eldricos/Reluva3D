// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/part_rules.h"
#include "engines/paganitzu/game/part_state.h"
#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/ui/console.h"
#include "engines/paganitzu/ui/part_stage.h"
#include "engines/paganitzu/ui/scene.h"

#include <cstdint>
#include <memory>

namespace reluva::paganitzu {

/** Whether Reluva can play Part `part` (1-3), and so whether the rest here can be made for it. */
bool isPlayed(int part);

/** The part's game before any is played. */
std::unique_ptr<PartState> makeState(int part);

/** A part's play: its state, the rules that change it, and the stage they're shown on. */
class Play {
public:
    virtual ~Play() = default;
    virtual PartState &state() = 0;
    virtual PartRules &rules() = 0;
    virtual PartStage &stage() = 0;
};

/** What the part tells once it's won, and between two of its rooms (Outcome::kMiddleScene), which only Part 2 does. */
///@{
void playEnding(int part, Scene &scene);
void playMiddleScene(int part, Scene &scene);
///@}

/** The painter and the console must outlive it. */
std::unique_ptr<Play> makePlay(int part, Painter &painter, Console &console, uint32_t seed);

} // namespace reluva::paganitzu
