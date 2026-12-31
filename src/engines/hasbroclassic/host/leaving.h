// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>

namespace reluva::hasbroclassic {

/** Where ClassicCard.exe's check of a picture is: the 34 bytes mendLeaving looks for. */
constexpr uint32_t kPictureCheck = 0x4a5a18;

/**
 * Lets ClassicCard.exe, loaded in `cpu`'s memory, be quit. As it leaves
 * (0x4a59a3) it goes through what's on the screen, and is to pass over
 * what has no picture any more, but checks for the picture before it has
 * read which one: the first time by whatever was left on the stack. In
 * Reluva that lets a missing one through, and it stops there reading
 * address 0. The two are put in their order.
 * @return False, changing nothing, where its code isn't as expected.
 */
bool mendLeaving(x86::Cpu &cpu);

} // namespace reluva::hasbroclassic
