// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/pointer_input.h"

#include <vector>

namespace reluva::legoloco {

/**
 * The game's controls, as the launcher's Game Controls lists them: the
 * pointer, its two buttons, and the keys the game acts on
 * (systems/running.md, Controls). Other keys are typed text, and go to
 * the game as they are.
 */
std::vector<input::Action> controlActions();

/** The controls as the shared pointer input takes them: a pointer the game reads where it is. */
input::PointerLayout controlLayout();

} // namespace reluva::legoloco
