// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/engine.h"

namespace reluva::cluemd {

/** Plays the game, from its title until the player leaves. */
Error play(System &system, const GameTarget &target);

} // namespace reluva::cluemd
