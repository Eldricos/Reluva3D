// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/formats/level.h"
#include "engines/tilepuzzle/ui/screen.h"

#include <functional>
#include <memory>
#include <optional>

namespace reluva::tilepuzzle {

/**
 * The pieces kept in the game's folder: `picked` gets the one to put down.
 * `copied` is the one that's been copied, as it would be put down, to be
 * kept with them. They're written and deleted at once, unlike the levels.
 */
std::unique_ptr<Screen> makePiecesScreen(std::optional<Level> copied, std::function<void(const Level &)> picked);

} // namespace reluva::tilepuzzle
