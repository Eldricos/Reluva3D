// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>

namespace reluva::tilepuzzle {

/** The game's title, with Play, Level Editor and Quit. */
std::unique_ptr<Screen> makeTitleScreen();
/** The game's levels to pick from, starting at the first not beaten yet. */
std::unique_ptr<Screen> makeLevelScreen();

} // namespace reluva::tilepuzzle
