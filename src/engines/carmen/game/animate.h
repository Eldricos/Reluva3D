// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/formats/animation.h"
#include "engines/carmen/game/screen.h"

#include <cstdint>
#include <span>

namespace reluva::carmen {

/** Waits till no sound plays; whatever the player does stops them (0857:0006). */
void waitForSounds(Screen &screen, Sounds &sounds);

/**
 * Plays an animation to its end, its sprites from a set of pictures. What
 * it leaves on the screen stays there. Ways of combining pixels that only
 * the game's older screens use aren't done; nor are steps for functions of
 * the program, which none of the game's has.
 * @param own The sounds that only this scene has, which its steps number after all others.
 */
void animate(Screen &screen, Sounds &sounds, const Animation &animation, const PictureBank &pictures,
             std::span<const uint16_t> own = {});

} // namespace reluva::carmen
