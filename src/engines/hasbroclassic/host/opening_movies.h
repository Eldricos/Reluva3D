// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

namespace reluva::hasbroclassic {

/**
 * Has ClassicCard.exe, loaded in `cpu`'s memory, not play the movies it
 * begins with (0x5625ee) and shows a new player (0x5625bf), as it
 * doesn't where it finds a nomovies.txt.
 * @return False, changing nothing, where its code isn't as expected.
 */
bool skipOpeningMovies(x86::Cpu &cpu);

} // namespace reluva::hasbroclassic
