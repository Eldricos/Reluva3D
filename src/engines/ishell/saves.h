// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/text.h"
#include "engines/engine.h"
#include "engines/ishell/game/element.h"

#include <filesystem>
#include <vector>

namespace reluva::ishell {

/**
 * Writes a title's table, and beside it (`<name>.times`) when each of its
 * rows last changed: the table itself doesn't say, and the launcher goes
 * on from the newest saved game.
 */
Error writeTable(const Table &table, const std::filesystem::path &file);

/**
 * The Crystal Key's saved games in its saves folder, a row of gmsv.tab
 * each, their names typed in `codePage`. Their IDs are the rows' numbers,
 * from 1.
 */
std::vector<SavedGameInfo> savedGames(const std::filesystem::path &folder,
                                      text::CodePage codePage = text::CodePage::kWindows1252);

} // namespace reluva::ishell
