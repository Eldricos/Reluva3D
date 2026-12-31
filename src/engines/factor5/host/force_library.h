// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::x86 {
class Win32Process;
}

namespace reluva::factor5 {

/**
 * Stands in for IFORCE2.DLL, Immersion's library the game comes with: it
 * loads the effects of `BUNDLE.003` and makes them on the DirectInput
 * device the game gives it, as
 * docs/engines/factor5/games/rogue/systems/force-feedback.md describes.
 */
void addForceLibrary(x86::Win32Process &process);

} // namespace reluva::factor5
