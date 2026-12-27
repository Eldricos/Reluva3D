// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Legacy's effects as Reluva's own programs (gfx::Renderer3D::createProgram;
// docs/engines/stlegacy/PLAN.md, phase 7), written in GLSL in shaders/ and
// compiled into shaders/compiled.h. So far one, the bump program: a
// surface lit by one directed light through a normal map, diffuse and
// specular, the kind of shading the bump effects do. Not yet any
// technique's own: that's slice 4.

#include "graphics/gfx3d.h"

#include <cstdint>

namespace reluva::stlegacy {

/** The bump program's vertex uniforms, bump.vert's Light block (std140). */
struct BumpVertexUniforms {
    float lightDirection[4] = {0, 0, 1, 0}; // xyz: towards the light, in the world
};
static_assert(sizeof(BumpVertexUniforms) == 16, "bump.vert's Light block");

/** The bump program's fragment uniforms, bump.frag's Material block (std140). */
struct BumpFragmentUniforms {
    float ambient[4] = {};             // rgb
    float diffuse[4] = {1, 1, 1, 0};   // rgb: the directed light's colour
    float specular[4] = {1, 1, 1, 16}; // rgb: the highlight's colour; w: its power
};
static_assert(sizeof(BumpFragmentUniforms) == 48, "bump.frag's Material block");

/** A surface the bump program draws: its textures and lights. */
struct BumpSurface {
    gfx::TextureId diffuse = 0;
    gfx::TextureId normal = 0;         // rgb: the normal in tangent space, 0 to 1 as -1 to 1
    gfx::TextureId specular = 0;       // 0: white
    gfx::Vec3 lightDirection{0, 0, 1}; // towards the light, in the world
    gfx::Vec3 ambient{};
    gfx::Vec3 light{1, 1, 1};
    gfx::Vec3 highlight{1, 1, 1};
    float power = 16;
};

/** The bump program's description (its samplers the diffuse, normal and specular maps; tangents read). */
gfx::ProgramDesc bumpProgram();

/**
 * Fills a draw call for a surface: through `program` (bumpProgram's, 0:
 * none) with `uniforms`, which must outlive the draw; and its fallback for
 * a renderer without programs, the diffuse texture lit per vertex by the
 * same lights, without the normal and specular maps.
 */
void bumpCall(const BumpSurface &surface, gfx::ProgramId program, BumpVertexUniforms &vertex,
              BumpFragmentUniforms &fragment, gfx::DrawCall &call);

} // namespace reluva::stlegacy
