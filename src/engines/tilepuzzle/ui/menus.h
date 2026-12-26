// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>

namespace reluva::tilepuzzle {

/** The game's title, with Play, Level Editor and Quit. */
std::unique_ptr<Screen> makeTitleScreen();
/** What Play leads to: the game's hub, or the lists if it has none. */
std::unique_ptr<Screen> makePickScreen(const Context &ctx);
/**
 * The lists a level is picked from: the chapters, or the levels if there are fewer than two.
 * They start at the level played last, or the one after it once that's beaten.
 */
std::unique_ptr<Screen> makeListScreen(const Context &ctx);

} // namespace reluva::tilepuzzle
