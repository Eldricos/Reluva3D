// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>

namespace reluva::tilepuzzle {

/** The game's title, with Play, Level Editor and Quit. */
std::unique_ptr<Screen> makeTitleScreen();
/**
 * What a game is picked from: its chapters, or its levels if it has fewer than two.
 * They start at the level played last, or the one after it once that's beaten.
 */
std::unique_ptr<Screen> makePickScreen(const Context &ctx);

} // namespace reluva::tilepuzzle
