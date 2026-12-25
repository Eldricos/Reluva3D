// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/** Plays the game's level of that index, and the ones after it. */
std::unique_ptr<Screen> makePlayScreen(const Context &ctx, size_t index);
/**
 * Plays a level for the editor, and goes back to it.
 * @param tune As Screen::tune has it.
 * @param won  Given the moves that beat it, each time it's beaten.
 */
std::unique_ptr<Screen> makeTestScreen(const Level &level, std::string tune,
                                       std::function<void(const std::string &solution)> won);

} // namespace reluva::tilepuzzle
