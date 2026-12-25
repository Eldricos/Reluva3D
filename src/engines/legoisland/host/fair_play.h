// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "emulation/x86/cpu.h"

#include <cstdint>
#include <functional>

namespace reluva::x86 {
class Win32Process;
} // namespace reluva::x86

namespace reluva::legoisland {

/**
 * Takes its makers' keys out of LEGO1.DLL, loaded at `dllBase`: those that
 * come with typing OGEL, and Z and the numeric keypad's + and -, which work
 * without it (docs/engines/legoisland/systems/achievements.md). Everything
 * else those keys do stays. Fails for a LEGO1.DLL that isn't known.
 */
Error leaveOutMakersKeys(x86::Cpu &cpu, uint32_t dllBase);

/**
 * Has LEGO1.DLL call `loading`, on the game's own thread, before a saved
 * player's progress takes the last one's place. Fails for a LEGO1.DLL that
 * isn't known.
 */
Error watchLoading(x86::Cpu &cpu, x86::Win32Process &process, uint32_t dllBase, const std::function<void()> &loading);

} // namespace reluva::legoisland
