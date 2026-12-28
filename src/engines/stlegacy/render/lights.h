// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Legacy's scene lights as the program gives each draw some of them
// (docs/engines/stlegacy/systems/scene.md): the scene's lights, directed,
// point and ambient (0x575940 to 0x575ac0), the ambient ones summed into
// the scene's ambient (0x56f860), and for an object, the few of the others
// nearest to reaching it, in the order the effects take them (0x56a4f0),
// and the material's ambient colour with the scene's added (0x56a110).

#include "engines/stlegacy/render/effects.h"
#include "graphics/gfx3d.h"

#include <array>
#include <cstdint>
#include <span>

namespace reluva::stlegacy {

/** A light's kind, as the program's light keeps it ([light]+0x100). */
enum class SceneLightKind : uint8_t {
    kDirected = 1, // dlight's (0x575a90)
    kPoint = 2,    // an object definition with pointLightColor (0x575940)
    kAmbient = 4,  // ambientlight's (0x575ac0)
};

/** A light of the scene, as 0x56ede0 keeps one: the light, its colour and its object's place. */
struct SceneLight {
    SceneLightKind kind = SceneLightKind::kPoint;
    gfx::Vec3 color{1, 1, 1};
    gfx::Vec3 position{};
    gfx::Vec3 forward{0, 0, 1}; // a directed light's way: its object's third axis
    // A point light's pointLightStart and pointLightRange (0x4c8e35, 0x4c8e60):
    // whole as far as the start, then fading over the range.
    float start = 1e9f;
    float range = 0;
};

/** The settings the lights are chosen by, with the program's values. */
struct LightSettings {
    int maxLights = 3;              // g_MaxLights (0x7447b8, registered at 0x6a0440)
    float directedDistance = 10000; // a directed light is put this far from the object (0x6b0aa8)
    float directedReach = 20000;    // and reaches so far whole (0x56a69e)
    float directedFade = 60000;     // then fades over this (0x56a6bf)
    float rangeScale = 3;           // a range of 1 or less: the start times this (0x7447b4)
};

/** The scene's ambient (0x56f860): every ambient light's colour, summed. */
gfx::Vec3 sceneAmbient(std::span<const SceneLight> lights);

/**
 * The lights a draw of an object is given (0x56a4f0), as 0x567b30 takes
 * them: each directed light put `directedDistance` behind the object
 * along its way, ranked -60,000; each point light that reaches the
 * object's sphere ranked by how far inside its start and range the sphere
 * reaches, the nearer to the edge first, one out of reach left out; the
 * scene's shadow light first of all with its flag set (the shadow pass's,
 * 0x567bc0); at most `maxLights`, the lower ranks first, an earlier light
 * first on a tie. Ambient lights aren't among them.
 * @param shadowLight The light the program flags ([[0x79fe08]+0xec]+0x14]+0x88), or -1
 * @return How many were given.
 */
int gatherLights(std::span<const SceneLight> lights, int shadowLight, const gfx::Vec3 &centre, float radius,
                 std::array<EffectLight, kMaxEffectLights> &out, const LightSettings &settings = {});

/**
 * Mad3D_MaterialAmbientColor as 0x56a110 sets it: the scene's ambient
 * times a scale ([[0x79fe08]+0xec]+0x94, 1 without it), plus the
 * material's, each channel clamped to 0 to 1; its alpha the material's.
 */
std::array<float, 4> materialAmbient(const gfx::Vec3 &scene, const std::array<float, 4> &material, float scale = 1);

} // namespace reluva::stlegacy
