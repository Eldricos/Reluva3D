// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bump techniques Low draws with (a pass a light), and DiffuseBump's
// at Medium and above, whose shadow pass adds the shadow map: the way to
// the pass's light in the surface's tangent space, for the pixel shader
// to light the normal map by; how much of the light reaches; and the
// point in the shadow map.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 5) in vec3 inTangent;
layout(location = 6) in vec3 inBinormal;

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outLight; // xyz: towards it, in tangent space; w: how much reaches
layout(location = 2) out vec4 outShadow;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = cloaked(view.viewProj * world);
    outUv = inUv;
    outShadow = shadowCoord(world);
    vec4 l = effectLight(0, world.xyz / world.w);
    outLight = vec4(normalize(toTangent(l.xyz, inTangent, inBinormal)), l.w);
}
