// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/cluemd/game/computers.h"
#include "engines/cluemd/game/match.h"
#include "engines/cluemd/game/players.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Saved games, in the original's own layout, so that each can go on with
// the other's (docs/engines/cluemd/formats/saves.md).

namespace reluva::cluemd {

/** What of a turn is left. */
enum class TurnPart : uint8_t {
    kAll,        ///< It hasn't begun; never in a saved game.
    kMoving,     ///< The dice are thrown.
    kSuggesting, ///< In a room, about to suggest or not; then on, if there are steps left.
    kDone,       ///< Only accusing, and letting the next player have their turn.
};

/** A game as it's saved. */
struct SavedGame {
    bool comments = true; ///< Comments, in the menu; and so Fast Game.
    bool fast = false;
    Players players;
    /** The game being played; none if the players are still being chosen. */
    std::optional<Match> match;
    TurnPart part = TurnPart::kMoving;
    Computers::Knowledge known; ///< What each computer player knows.
};

/** Every saved game's size, in bytes. */
constexpr size_t kSavedGameSize = 4269;
/** How much of a game's history a saved game holds: its end, if there's more. */
constexpr size_t kSavedHistory = 100;

/** The bytes to save. */
std::vector<uint8_t> writeSavedGame(const SavedGame &game);
/** Reads one, for a game on `board`, which has to outlive it; fails if anything in it can't be. */
Error readSavedGame(const std::vector<uint8_t> &bytes, const Board &board, SavedGame &out);

} // namespace reluva::cluemd
