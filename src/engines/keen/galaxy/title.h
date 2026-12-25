// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What episodes 4 and 5 show while nobody plays. See
// docs/engines/keen/systems/galaxy-title.md.

namespace reluva::keen::galaxy {

struct Game;

/**
 * Shows the title, the story, the high scores and the demos in turn, and
 * plays the games asked for meanwhile: first the one that Game::request has.
 */
[[noreturn]] void runTitle(Game &game);

} // namespace reluva::keen::galaxy
