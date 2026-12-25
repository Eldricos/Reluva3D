// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/scoobydoo/host/mystery_progress.h"

#include <functional>

namespace reluva::x86 {
class Cpu;
class Win32Process;
} // namespace reluva::x86

namespace reluva::scoobydoo {

/**
 * Has Scooby.exe tell `progress` of a player signing in and of mistakes in
 * the puzzles. Call it once the program is loaded; fails for one that
 * isn't known.
 * @param progress Must outlive the run.
 * @param signingIn Called, on the game's own thread, before a player's mystery takes the last one's place.
 */
Error watchProgress(x86::Cpu &cpu, x86::Win32Process &process, MysteryProgress &progress,
                    const std::function<void()> &signingIn);

} // namespace reluva::scoobydoo
