// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"

namespace reluva::paganitzu {

/** How many sounds Part `part` (1-3) has, numbered from 1. */
int soundCount(int part);

/**
 * One of the sounds the part's program makes with the PC speaker
 * (docs/engines/paganitzu/systems/sounds.md); empty for a number it has no
 * sound for.
 */
audio::Sound makeSound(int part, int number);

} // namespace reluva::paganitzu
