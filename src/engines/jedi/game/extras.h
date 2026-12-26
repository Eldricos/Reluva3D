// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/engine.h"
#include "engines/jedi/screen.h"

#include <map>
#include <string>
#include <vector>

namespace reluva::jedi {

/** What the launcher offers that the original can't do, each as the original until the player chooses it. */
std::vector<GameOption> extraOptions();

/** How large and how wide a screen the player chose to have the game on. */
ScreenSize screenSizeOf(const std::map<std::string, std::string> &settings);

} // namespace reluva::jedi
