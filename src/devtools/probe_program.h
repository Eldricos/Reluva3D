// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// A program for trying gfx::Renderer3D's programs (shaders/probe.vert,
// flat.vert and probe.frag), drawn by the render check's fifth frame and
// common.unit.renderer3d: uniforms in both stages, the tangent stream, and
// a sampler of each texture type.

#include "devtools/shaders/compiled.h"
#include "graphics/gfx3d.h"

namespace reluva::probe {

/** The vertex shader's own uniforms (std140). */
struct VertexUniforms {
    float tint[4] = {1, 1, 1, 1}; // times the vertex colour
    float shown[4] = {};          // x: 0 that, 1 the tangent, 2 the binormal (-1 to 1 as 0 to 1)
};
static_assert(sizeof(VertexUniforms) == 32, "probe.vert's Probe block");

/** What the fragment shader picks. */
enum class Pick : int { kColor, kFirst, kCube, kVolume, kFourth };

/** The fragment shader's uniforms (std140). */
struct FragmentUniforms {
    float scale[4] = {1, 1, 1, 1};
    float at[4] = {};   // xyz: the cube's direction; w: the volume's third coordinate
    float pick[4] = {}; // x: a Pick
};
static_assert(sizeof(FragmentUniforms) == 48, "probe.frag's Probe block");

/**
 * The program's description: its samplers a 2D texture (DrawCall::texture),
 * a cube, a volume and a 2D texture (the stages'); with `tangents`, the
 * vertex shader that reads them, else the one that doesn't.
 */
inline gfx::ProgramDesc desc(bool tangents) {
    gfx::ProgramDesc d;
    if (tangents)
        d.vertex = {shaders::kProbeVertexSpirv, sizeof(shaders::kProbeVertexSpirv), shaders::kProbeVertexMsl};
    else
        d.vertex = {shaders::kFlatVertexSpirv, sizeof(shaders::kFlatVertexSpirv), shaders::kFlatVertexMsl};
    d.fragment = {shaders::kProbeFragmentSpirv, sizeof(shaders::kProbeFragmentSpirv), shaders::kProbeFragmentMsl};
    d.samplers = {gfx::TextureType::k2D, gfx::TextureType::kCube, gfx::TextureType::kVolume, gfx::TextureType::k2D};
    d.vertexUniformBytes = sizeof(VertexUniforms);
    d.fragmentUniformBytes = sizeof(FragmentUniforms);
    d.tangents = tangents;
    return d;
}

} // namespace reluva::probe
