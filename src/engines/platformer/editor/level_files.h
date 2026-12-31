// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/platformer/formats/level.h"
#include "engines/platformer/formats/project.h"
#include "engines/platformer/formats/save.h"

#include <string>
#include <string_view>
#include <vector>

namespace reluva::platformer {

/**
 * Whether two names are of one level's file: the same but for the case of
 * their letters, as the game finds files.
 */
bool sameLevelFile(std::string_view a, std::string_view b);

/**
 * Where a level names a level file `file`, each as a short phrase: "next",
 * "Entrance at 4, 5: Level", "Gate at 9, 2: Also Needs". In order, next first.
 */
std::vector<std::string> levelNamesIn(const Level &level, std::string_view file);

/**
 * Changes each name of the level file `from` to `to` in a level (its next,
 * and its objects' levels and Also Needs), or in a saved game (its map and
 * level, the levels done and the goal items taken in it).
 * @return How many names were changed.
 */
///@{
int renameLevelIn(Level &level, std::string_view from, const std::string &to);
int renameLevelIn(Progress &progress, std::string_view from, const std::string &to);
///@}

/**
 * The episodes that game.ini starts in the level file `file` of `folder`
 * (levelsFolder): those of that folder whose start, or [game]'s for one
 * without, it is; -1 for the game's own, for a game without episodes.
 */
std::vector<int> startedIn(const Project &project, std::string_view file, const std::string &folder);

/**
 * The same in game.ini: the start of each episode whose levels are in
 * `folder` (levelsFolder), or of the game, for one without episodes. An
 * episode there that starts where [game] says is given its own start,
 * so that the others' stays as it was.
 * @return How many names were changed.
 */
int renameLevelIn(Project &project, std::string_view from, const std::string &to,
                  const std::string &folder = kLevelsFolder);

/**
 * Changes each link in a level to the object named `from` (a switch's,
 * plate's, holder's, teleporter's or enemy's Target) to `to`.
 * @return How many were changed.
 */
int renameLinksIn(Level &level, std::string_view from, const std::string &to);

/** Changes each of a level's exits that leads to `level` and arrives at `from` to arrive at `to`; how many. */
int renameArrivalsIn(Level &level, std::string_view toLevel, std::string_view from, const std::string &to);

} // namespace reluva::platformer
