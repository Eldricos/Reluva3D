// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/ui/screen.h"

#include <memory>
#include <string>

namespace reluva::tilepuzzle {

/** Walks the game's hub, starting at the door gone in by last, and plays the levels behind its doors. */
std::unique_ptr<Screen> makeHubScreen(const Context &ctx);
/** Tries a hub out for the editor: every chapter is open, and nothing that's won there is kept. */
std::unique_ptr<Screen> makeHubTest(const Level &hub, std::string tune);

} // namespace reluva::tilepuzzle
