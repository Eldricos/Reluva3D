// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/platformer/formats/demo.h"
#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace reluva::platformer {

/**
 * The sample game, Skyseed Valley: every part of it the engine's own, made
 * here (docs/engines/platformer/systems/sample-game.md). Its game.ini.
 */
Project sampleProject(const std::string &title);

/** Its levels and world map, by file name; the map first. */
std::vector<std::pair<std::string, Level>> sampleLevels();

/**
 * Its demo, demos/meadow.txt: Bramble Meadow played through at Normal,
 * written here as runs of presses, as a demo file has them.
 */
Demo sampleDemo();

/**
 * Writes a new game into `dir`, which is made if it isn't there: the
 * sample game, or with `empty` just a game.ini and a small level to start
 * from. A folder that has a game.ini already is left as it is.
 * @param episodes With `empty`, so many episodes (`episode1`, ...), each a
 *        level in its own folder of levels/, each needing the one before;
 *        0 for a game of one.
 */
Error writeNewGame(const std::filesystem::path &dir, const std::string &title, bool empty, int episodes = 0);

} // namespace reluva::platformer
