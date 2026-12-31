// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>

namespace reluva::strata {

class Canvas;

/** Where the status bar's face looks. */
enum class FaceLook { kAhead, kLeft, kRight };

/** The face's mouth. */
enum class FaceMouth {
    kCalm,
    kGrim, // hurt badly, or hit from the side
    kOuch, // hit from ahead
    kGrin, // just picked something up
};

/** What the status bar's face shows. */
struct Face {
    int hurt = 0; // 0 well to 4 badly hurt, by health: bruises, cuts and blood
    FaceLook look = FaceLook::kAhead;
    FaceMouth mouth = FaceMouth::kCalm;
    bool dead = false;
    bool glow = false; // invulnerable: the eyes shine

    bool operator==(const Face &) const = default;
};

/**
 * The face for a player with `health`, at World::time() `time`: hit at
 * `hurtAt` (0 never) from `toward` radians off where they face (more
 * to the left), with `bonusFlash` left of a pickup's, and whether
 * they're invulnerable. A second after a hit it looks the way the hit
 * came; otherwise it glances about now and then.
 */
Face faceFor(int health, uint32_t time, uint32_t hurtAt, float toward, int bonusFlash, bool invulnerable);

/** Draws `face` `height` pixels high, its top left at x, y: 12 by 14 blocks, so 6/7 as wide as high. */
void drawFace(Canvas &c, int x, int y, int height, const Face &face);

} // namespace reluva::strata
