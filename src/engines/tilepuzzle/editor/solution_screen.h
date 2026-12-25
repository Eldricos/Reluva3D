// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/game/breakage.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/**
 * Plays a recording on a level for its designer, who can stop it, go
 * through it a move at a time and go to any place in it.
 * @param breakage Where it goes wrong, if it does: it starts there, stopped.
 */
std::unique_ptr<Screen> makeSolutionScreen(const Level &level, const std::string &run, const Breakage &breakage);

} // namespace reluva::tilepuzzle
