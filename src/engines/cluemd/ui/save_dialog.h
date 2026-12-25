// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/cluemd/ui/stage.h"

#include <string>
#include <vector>

namespace reluva::cluemd {

/**
 * Asks which saved game to load, or to save to: its name, typed or chosen
 * from `saves` (0152:067e). `name` starts as the one offered; false if
 * they'd rather not, or on leaving, and `name` is then as it was.
 */
bool chooseSave(Stage &stage, const GameText &text, const std::string &title, const std::vector<std::string> &saves,
                std::string &name);

} // namespace reluva::cluemd
