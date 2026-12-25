// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/formats/animation.h"
#include "engines/carmen/game/screen.h"

namespace reluva::carmen {

/** Waits till no sound plays; whatever the player does stops them (0857:0006). */
void waitForSounds(Screen &screen, Sounds &sounds);

/**
 * Plays an animation to its end, its sprites from a set of pictures. What
 * it leaves on the screen stays there. Its steps for functions of the
 * program aren't done, which only animations of a case have; nor are other
 * ways of combining pixels, which only the game's older screens use.
 */
void animate(Screen &screen, Sounds &sounds, const Animation &animation, const PictureBank &pictures);

} // namespace reluva::carmen
