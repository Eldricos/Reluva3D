// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"

#include <functional>
#include <string>

namespace reluva::x86 {
class Win32Process;
} // namespace reluva::x86

namespace reluva::sith {

/**
 * Takes the cheats typed in play out of `program` (GameInfo::program), once
 * loaded: none of their words is known any more
 * (docs/engines/sith/games/mots/systems/achievements.md). Fails for a
 * program that isn't known.
 */
Error leaveOutCheats(x86::Cpu &cpu, const std::string &program);

/**
 * Has `program` call `loading` on its own thread as it starts to restore a
 * saved game (true) and once it has (false). Fails for a program that isn't
 * known.
 */
Error watchLoading(x86::Cpu &cpu, x86::Win32Process &process, const std::string &program,
                   const std::function<void(bool)> &loading);

} // namespace reluva::sith
