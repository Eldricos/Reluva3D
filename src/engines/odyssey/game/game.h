// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Knights of the Old Republic running: the logos' films, then the main
// menu (systems/menus.md).

#include "engines/engine.h"
#include "engines/odyssey/kotor/game_ini.h"

#include "common/types.h"

namespace reluva::odyssey {

/** The window's size the game takes from its ini, by 0x5ed3c0. */
struct WindowSize {
    int width = 800;
    int height = 600;
};

/**
 * `[Graphics Options]` `Width` and `Height`, each kept only if it's one of
 * the game's own (800, 1024, 1280 or 1600 wide; 600, 768, 960 or 1200
 * high), else 800 x 600 for both.
 */
WindowSize windowSizeOf(const kotor::GameIni &ini);

/** The films the game plays as it starts, in turn: by 0x5ff1d9. */
inline constexpr const char *kLogoFilms[] = {"leclogo", "biologo", "legal"};

/** Runs the game in `target`'s folder until the player quits. */
Error runGame(System &sys, const GameTarget &target);

} // namespace reluva::odyssey
