// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/sprites.h"
#include "engines/strata/game/world.h"
#include "engines/strata/render/renderer.h"

#include <vector>

namespace reluva::strata {

/**
 * The player's view of a World between two ticks, so it moves smoothly at
 * any frame rate: `frac` 0 draws it as the last tick began, 1 as it left
 * it. Its place, eye, angle (the short way round) and pitch all move so.
 */
Camera playerCamera(const World &world, float frac);

/** The things to draw: every actor but the player, each at its current frame, between ticks. */
void worldSprites(const World &world, const SpriteSet &sprites, float frac, std::vector<SpriteInstance> &out);

/**
 * Each sector's floor and ceiling between ticks, by sector, for
 * Renderer::render: moving ones drawn smoothly, while the world's rules
 * keep to the sectors' own heights.
 */
void drawnPlanes(const World &world, float frac, std::vector<PlaneHeights> &out);

/**
 * Draws the player's weapon over `frame`, swaying as they walk, lit by
 * where they stand: the weapon pictures are made for a frame 200 high,
 * and scaled to this one.
 */
void drawWeapon(Frame &frame, const World &world, const SpriteSet &sprites, const Palette &palette, float frac);

} // namespace reluva::strata
