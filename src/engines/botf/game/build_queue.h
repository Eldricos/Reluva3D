// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/botf/formats/save_game.h"

// A player's system's production queue, changed from the system screen
// (docs/engines/botf/systems/system-screen.md, "The build queue").

namespace reluva::botf {

/** Trade goods' build order: what a system builds with nothing queued. */
constexpr int kBuildTradeGoods = 5;

/**
 * Adds one of `item` (its count ignored) to the end of the queue of the
 * system `system` (its number in systInfo): to the last item if that's
 * the same, in place of trade goods if they're all it holds.
 * @return Whether it was added: not with the queue full.
 */
bool queueBuild(SavedGame &game, int system, const QueuedBuild &item);

/**
 * Takes the `index`th item off the system's queue, leaving trade goods
 * if it empties; trade goods alone can't be taken off.
 * @return Whether the queue changed.
 */
bool unqueueBuild(SavedGame &game, int system, int index);

} // namespace reluva::botf
