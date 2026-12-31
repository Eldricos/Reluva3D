// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/win16_bindings.h"

#include <vector>

namespace reluva::simant {

/** The game's controls, and the keys of its program they are (docs/engines/simant/systems/controls.md). */
const std::vector<x86::Win16Control> &controls();

} // namespace reluva::simant
