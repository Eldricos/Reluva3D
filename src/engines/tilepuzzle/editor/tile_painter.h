// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <memory>

namespace reluva::tilepuzzle {

/**
 * Draws the game's own pictures, starting with that tile's. They're saved
 * by themselves, into the game's sheet, not with its levels; Context::art
 * has them from then on.
 */
std::unique_ptr<Screen> makeTilePainter(Tile tile);

} // namespace reluva::tilepuzzle
