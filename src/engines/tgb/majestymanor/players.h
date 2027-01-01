// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/engine.h"

#include <functional>
#include <string>
#include <vector>

namespace reluva::tgb {
class Program;
}

namespace reluva::tgb::majestymanor {

/**
 * The investigators that the game has saved, the last to have played first.
 * Their IDs are their places in the game's list, from 0
 * (docs/engines/tgb/games/majestymanor/formats/xav.md).
 */
std::vector<SavedGameInfo> savedPlayers(const GameTarget &target);

/**
 * Takes a game that has just been started past its logos and letters and
 * through its menu, as its player would, unseen and faster.
 * @param goesOn Asked every so often; false gives up.
 * @return False if the investigator isn't on the menu, or the menu never comes.
 */
bool resume(Program &program, const std::string &id, const std::function<bool()> &goesOn);

} // namespace reluva::tgb::majestymanor
