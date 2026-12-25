// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/input_actions.h"
#include "engines/cluemd/ui/menu_bar.h"

#include <string_view>
#include <vector>

// Commands of the menus that can be given without opening one, by whatever
// Game Controls has for them. The original has none
// (docs/engines/cluemd/KNOWN_DIFFERENCES.md).

namespace reluva::cluemd {

/** What Game Controls lists for them. */
std::vector<input::Action> shortcutActions();
/** The command of an action's id; kNone if it's none of these. */
Command shortcut(std::string_view id);

} // namespace reluva::cluemd
