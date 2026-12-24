// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/yahtzee/progress.h"

#include <functional>
#include <string>

namespace reluva::x86 {
class Cpu;
class Win32Process;
} // namespace reluva::x86

namespace reluva::yahtzee {

/**
 * Has the retail program tell `progress` what happens in it. Call it once
 * the program is loaded; fails for one that isn't known.
 * @param executable The edition's program, by its file name.
 * @param progress Must outlive the run.
 * @param judge Called after all but a match's beginning, on the game's own thread.
 */
Error watchProgress(x86::Cpu &cpu, x86::Win32Process &process, const std::string &executable, Progress &progress,
                    const std::function<void()> &judge);

} // namespace reluva::yahtzee
