// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <optional>

namespace reluva::keen::vorticons {

struct Data;
struct Game;

/** Whether an episode's data has all that episode 1 draws and plays: it finds things by their numbers. */
Error checkEpisode1(const Data &data);

/** Runs episode 1 until the player leaves, which throws GameLeft; from saved game `slot`, if there's one. */
[[noreturn]] void playEpisode1(Game &game, std::optional<char> slot);

} // namespace reluva::keen::vorticons
