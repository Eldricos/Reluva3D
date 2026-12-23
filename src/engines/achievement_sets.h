// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/achievements.h"
#include "engines/engine.h"

#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

/** The games with a set built in (engines/<engine>/achievements/<game id>.ini): their engine's id and their own. */
std::vector<std::pair<std::string, std::string>> gamesWithAchievements();
/** The game's own set, or why it has none that can be used. */
Error builtInAchievements(const std::string &engineId, const std::string &gameId, achievements::AchievementSet &out);
/** What the game's unlocks are kept under (achievements::UnlockStore). */
std::string achievementsName(const std::string &engineId, const std::string &gameId);
/** Where every game's unlocks are kept, in Reluva's data folder. */
std::filesystem::path achievementsPath(const std::filesystem::path &dataDir);

/**
 * A session for `target`, to be its GameTarget::achievements, which shows
 * the player each unlock (System::showMessage). It is always casual: there
 * are no checks for fair play yet.
 * @param system, unlocks Must outlive the session.
 * @return Null for a game without achievements.
 */
std::unique_ptr<achievements::Session> startAchievements(System &system, const GameTarget &target,
                                                         achievements::UnlockStore &unlocks);

} // namespace reluva
