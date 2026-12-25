// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/animation.h"
#include "engines/carmen/game/screen.h"

namespace reluva::carmen {

/**
 * Plays an animation to its end, its sprites from a set of pictures. What
 * it leaves on the screen stays there. Its steps for sounds, for functions
 * of the program and for other ways of combining pixels aren't done: the
 * title's, the only one Reluva plays so far, has none.
 */
void animate(Screen &screen, const Animation &animation, const PictureBank &pictures);

} // namespace reluva::carmen
