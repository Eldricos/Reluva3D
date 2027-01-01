// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/battlegammon/game.h"

#include <cstdint>
#include <span>
#include <vector>

namespace reluva::director::battlegammon {

/** A saved game, `.bbg` (docs/engines/director/games/battlegammon/formats/bbg.md). */
struct Save {
    Table table;
    std::array<GamePlayer, kPlayers> players;
    std::vector<Position> history; ///< one position at least
};

/** Reads a file. Any that couldn't come from a game is refused. */
Error readSave(std::span<const uint8_t> bytes, Save &out);
std::vector<uint8_t> writeSave(const Save &save);

} // namespace reluva::director::battlegammon
