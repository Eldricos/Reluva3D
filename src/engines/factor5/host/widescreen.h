// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"

#include <string_view>
#include <vector>

namespace reluva::factor5 {

/**
 * The width, at 480 lines, of a screen shaped `shape` (16:9, 16:10 or
 * 21:9); 0 for anything else, which is the game's own 4:3.
 */
int wideWidth(std::string_view shape);

/**
 * Has release 1.3's program, loaded in `cpu` and not yet run, fly on a
 * screen `width` by 480 or the same shape larger, seeing more at the sides:
 * its modes, its view and landscape, and its gauges, moved out to the
 * edges. Its menus stay 640 by 480
 * (docs/engines/factor5/games/rogue/systems/widescreen.md).
 * @param width Even, and at least 640.
 * @return The modes the game may now ask for, to be offered it; none if it
 *   isn't that release or not such a width, nothing then changed.
 */
std::vector<x86::DirectX::Mode> widen(x86::Cpu &cpu, int width);

} // namespace reluva::factor5
