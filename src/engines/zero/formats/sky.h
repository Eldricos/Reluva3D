// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/zero/formats/config.h"
#include "graphics/gfx3d.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::zero {

/** A model round the camera: the sky itself, mountains far off... */
struct SkyDome {
    std::string geometry;
    float movement = 1; ///< How much of the camera's way it goes along with.
    float offset = 0;   ///< How high the camera is when it's level with it.
};

/**
 * A map's light, fog and far distance, from its "sky_" chunk
 * (docs/engines/zero/games/swbf/formats/sky.md). Colours are 0 to 1,
 * distances in metres, along the view.
 */
struct Sky {
    gfx::Vec3 ambientTop{0.5f, 0.5f, 0.5f};    ///< On what faces up.
    gfx::Vec3 ambientBottom{0.5f, 0.5f, 0.5f}; ///< On what faces down.
    gfx::Vec3 sun{0.7f, 0.7f, 0.7f};
    gfx::Vec3 toSun{0, 0.8f, 0.6f};

    float nearFade = 300; ///< Where what's near starts to give way to the far scene, and
    float nearEnd = 500;  ///< where it has.
    float farEnd = 3000;  ///< How far the far scene's objects are drawn.
    gfx::Vec3 nearFog{};  ///< The near scene's fog; only where there's no far scene (hasFar()).

    gfx::Vec3 fog{0.5f, 0.5f, 0.5f}; ///< The far scene's.
    float fogNear = 0;
    float fogFar = 0; ///< 0: no fog.

    bool ground = true;       ///< Whether the terrain is drawn.
    std::string farTexture;   ///< The coarse ground's picture, over the whole of it.
    std::string farDetail;    ///< Laid over that; empty for none.
    float farDetailScale = 1; ///< How many times it goes in a cell.
    std::vector<SkyDome> domes;

    /** Whether there's a scene beyond the near one; without, the near one ends in nearFog. */
    bool hasFar() const { return farEnd > nearFade; }
};

/** Takes what the game reads from a "sky_" chunk's settings. */
Sky readSky(const ConfigItem &config);

} // namespace reluva::zero
