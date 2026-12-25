// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/sprites.h"
#include "engines/strata/game/world.h"
#include "engines/strata/render/renderer.h"

#include <vector>

namespace reluva::strata {

/**
 * The player's view of a World between two ticks (`frac` 0 at the last,
 * 1 at the next), so it moves smoothly at any frame rate.
 */
Camera playerCamera(const World &world, float frac);

/** The things to draw: every actor but the player, each at its current frame, between ticks. */
void worldSprites(const World &world, const SpriteSet &sprites, float frac, std::vector<SpriteInstance> &out);

/**
 * Draws the player's weapon over `frame`, swaying as they walk, lit by
 * where they stand: the weapon pictures are made for a frame 200 high,
 * and scaled to this one.
 */
void drawWeapon(Frame &frame, const World &world, const SpriteSet &sprites, const Palette &palette, float frac);

} // namespace reluva::strata
