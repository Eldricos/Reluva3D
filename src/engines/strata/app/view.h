// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/strata/content/sprites.h"
#include "engines/strata/game/world.h"
#include "engines/strata/render/renderer.h"

#include <vector>

namespace reluva::strata {

/**
 * The mouse's turning and looking, which the view shows as they come
 * rather than a tick later, in TickInput's units: what the view showed of
 * the motion the last tick was played with (kept whole, not eased in
 * again) and what no tick has taken yet.
 */
struct MouseView {
    float tickedTurn = 0;
    float tickedLook = 0;
    float pendingTurn = 0;
    float pendingLook = 0;
};

/**
 * The player's view of a World between two ticks, so it moves smoothly at
 * any frame rate: `frac` 0 draws it as the last tick began, 1 as it left
 * it. Its place, eye, angle (the short way round) and pitch all move so,
 * the mouse's part of the angle and pitch as `mouse` has it. After a jump
 * (World::viewJumped()) it's drawn as it is, the mouse's last tick and all.
 * `player` is whose eyes it is.
 */
Camera playerCamera(const World &world, float frac, const MouseView &mouse = {}, int player = 0);

/**
 * The things to draw: every actor but `viewer`, the player looking, each
 * at its current frame, between ticks, from the side of it `eye` sees;
 * the other players and their bodies in their colours.
 */
void worldSprites(const World &world, const SpriteSet &sprites, float frac, Vec2 eye, std::vector<SpriteInstance> &out,
                  int viewer = 0);

/**
 * Each sector's floor and ceiling between ticks, by sector, for
 * Renderer::render: moving ones drawn smoothly, while the world's rules
 * keep to the sectors' own heights.
 */
void drawnPlanes(const World &world, float frac, std::vector<PlaneHeights> &out);

/**
 * The light the player's muzzle flash adds to the view now (Renderer::extraLight): the weapon's flash_light while its
 * flash lasts, the last tick of it half, and a third of that with `lessFlashing`; 0 for none.
 */
int muzzleLight(const World &world, bool lessFlashing, int player = 0);

/**
 * Draws the player's weapon over `frame`, swaying as they walk, lit by
 * where they stand: the weapon pictures are made for a frame 200 high,
 * and scaled to this one.
 */
void drawWeapon(Frame &frame, const World &world, const SpriteSet &sprites, const Palette &palette, float frac,
                int player = 0);

} // namespace reluva::strata
