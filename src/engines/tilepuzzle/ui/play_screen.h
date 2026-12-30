// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/game/playthrough.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace reluva::tilepuzzle {

/** Plays the game's level of that index, and the ones after it. */
std::unique_ptr<Screen> makePlayScreen(const Context &ctx, size_t index);
/** Goes on with the game left in a level, by the level's file; null if there's none that can be. */
std::unique_ptr<Screen> makeResumedScreen(const Context &ctx, const std::string &file);
/**
 * Plays a level for the editor, and goes back to it.
 * @param tune As Screen::tune has it.
 * @param won  Given the moves that beat it, each time it's beaten.
 * @param from Where to go on from, and to come back to on starting again; else the level's start.
 */
std::unique_ptr<Screen> makeTestScreen(const Level &level, std::string tune,
                                       std::function<void(const std::string &solution)> won,
                                       std::optional<Playthrough> from = std::nullopt);

} // namespace reluva::tilepuzzle
