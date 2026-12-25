// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/ui/stage.h"

namespace reluva::cluemd {

/** Shows the title and the two scenes in the study; a press, Enter or Escape cuts each short. */
void showOpening(Stage &stage, const Pictures &pictures);

} // namespace reluva::cluemd
