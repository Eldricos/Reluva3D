// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bump techniques Low draws with (a pass a light): the way to the
// pass's light turned into the model and then into the surface's tangent
// space, by the tangent frame as the mesh gives it, for the pixel shader
// to light the normal map by; and how much of the light reaches.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 5) in vec3 inTangent;
layout(location = 6) in vec3 inBinormal;

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outLight; // xyz: towards it, in tangent space; w: how much reaches

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = cloaked(view.viewProj * world);
    outUv = inUv;
    vec4 l = effectLight(0, world.xyz / world.w);
    // Into the model by the transpose of its turn, which is its inverse
    // only for a turn without scale.
    vec3 m = normalize(transpose(mat3(view.model)) * l.xyz);
    vec3 t = vec3(dot(inTangent, m), dot(inBinormal, m), dot(inNormal, m));
    outLight = vec4(normalize(t), l.w);
}
