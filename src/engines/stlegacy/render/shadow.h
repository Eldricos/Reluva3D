// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Legacy's shadow maps (docs/engines/stlegacy/systems/effects.md, the
// shadow map): how big the program makes one for an object by Graphics
// Detail and how big the object is on the screen (0x580080), the light's
// view of it that the depth pass draws by and the lit passes look it up by
// (0x5803d0), and the settings those read (Mad3D_ShadowUtil.cpp's,
// registered at 0x6a0b30 to 0x6a0bae).

#include "engines/stlegacy/render/effects.h"
#include "graphics/gfx3d.h"

namespace reluva::stlegacy {

/** The settings the shadow maps read, with the program's defaults. */
struct ShadowSettings {
    float camDist = 10000;      // g_fCamDist (0x744cf4): the light's eye this much further off
    float camNear = 5;          // g_fCamNear (0x744cf8)
    float receiverCutoff = 100; // g_fShadowReceiverCutoff (0x744cfc): smaller on the screen, not drawn into its own map
};

/**
 * The side of the square shadow map the program makes for an object of
 * `screenSize` (0x580080): 0, none, at Low and for small ones; at Medium
 * 32 from 64 up to 256 from 512, High one step bigger, Very High two.
 * @param screenSize The object's radius on the screen, in pixels (0x581193's, inferred)
 */
int shadowMapSize(GraphicsDetail detail, float screenSize);

/**
 * How big an object is on the screen, as 0x581193 to 0x5811eb work it out
 * (partly inferred): its radius times half the screen's height over its
 * distance times the tangent of half the field of view.
 */
float shadowScreenSize(float radius, float distance, float fovY, int screenHeight);

/** The light's view of an object (0x5803d0): orthographic, round the object's sphere. */
struct ShadowView {
    gfx::Mat4 view = gfx::identity();
    gfx::Mat4 projection = gfx::identity();
    gfx::Mat4 viewProj = gfx::identity(); // the world into the map's clip space, EffectInputs::shadow
    gfx::Vec3 eye{};
};

/**
 * The light's view of a sphere: from far off along `toLight` (unit, from the
 * centre: the way to a point light, or against a directed light's), looking
 * at the centre, the map as wide as the sphere, its depth from camNear to
 * past the sphere's far side.
 * @param up The world's up, which turns the map about the light's axis
 *           (Direct3D's (0, 1, 0) in the game's axes); another axis where the
 *           light lies along it, where the program's matrix has none (Reluva's).
 */
ShadowView shadowView(const gfx::Vec3 &toLight, const gfx::Vec3 &centre, float radius, const gfx::Vec3 &up,
                      const ShadowSettings &settings = {});

/** The program's choice whether the receiver is drawn into its own map: at the cutoff's size or more (0x581231). */
bool receiverInMap(float screenSize, const ShadowSettings &settings = {});

} // namespace reluva::stlegacy
