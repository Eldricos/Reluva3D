// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/**
 * Searches for a level's solution, until there's one, it has taken as much
 * memory as it may, or it's stopped. `found` gets the solution, once the
 * screen has gone.
 */
std::unique_ptr<Screen> makeSolverScreen(const Level &level, std::function<void(Context &, const std::string &)> found);

} // namespace reluva::tilepuzzle
