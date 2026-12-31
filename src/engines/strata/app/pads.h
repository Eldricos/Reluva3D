// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"
#include "engines/strata/game/world.h"

#include <cstdint>

namespace reluva::strata {

/**
 * A tick's input from a pad, for players 2 to 4 in split screen, by a
 * fixed layout, as the first player's pad is by default: the left stick
 * walks and strafes, the right turns and looks, the right trigger fires,
 * X uses, A jumps, the shoulders change weapon, the right stick's click
 * centres the view, and the left trigger held walks when running is on
 * (and runs when it isn't).
 * @param held the pad's buttons as the last tick had them, so that a press
 *     counts once; updated
 */
TickInput padInput(const GamepadState &pad, uint32_t &held, bool alwaysRun);

/** Whether the pad's Start was pressed since `held`, the buttons padInput last saw. */
bool padStart(const GamepadState &pad, uint32_t held);

} // namespace reluva::strata
