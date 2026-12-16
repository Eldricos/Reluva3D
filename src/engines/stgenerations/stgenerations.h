// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/content_layout.h"
#include "common/content_script.h"
#include "engines/engine.h"
#include "engines/stgenerations/game/generations.h"

#include <functional>
#include <memory>

namespace reluva::stgenerations {

/** Makes what an Engine runs: the game, or the data viewer, a Generations too. */
using MakeGame = std::function<std::unique_ptr<Generations>(Platform *platform, Options options)>;

/**
 * Runs what `make` makes for `target` as the launcher's settings for the
 * game set it up (reluva.ini): its options, the console output, the mixer
 * and its volumes. The game's Engine runs the game with it, the data
 * viewer's the viewer.
 */
Error runGame(System &system, const GameTarget &target, const MakeGame &make);

/**
 * Where the game's files go in a mod's package: in a folder named as the
 * archive they're members of (COMMON.DAT, STELLAR.DAT...), or MOVIE for
 * the movies.
 */
ContentLayout contentLayoutFor();

/**
 * On a mod profile's start, its save folder takes the game's settings (the
 * menu's, kept in the game's folder) from the game played without one,
 * unless it has its own.
 */
void takeGameSettings(const GameTarget &target);

/**
 * What a mod's script may use (P6.8): sized for the game's files (its
 * movies, the largest, about 30 MB), and never to write a script.
 */
ContentScriptLimits scriptLimits();

} // namespace reluva::stgenerations
