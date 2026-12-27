// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The techniques that light the vertex's own normal per pixel (render/
// effects.h's kPixelLit), a pass a light: the normal, the way to the light
// and the half vector, all in the world. SpecularFull hands them on packed
// from -1 to 1 into 0 to 1, the light's reach with them (a quirk its pixel
// shader keeps: it takes the packed reach).
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec4 outLight;
layout(location = 3) out vec3 outHalf;
layout(location = 4) out vec2 outDetailUv;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = cloaked(view.viewProj * world);
    outUv = inUv;
    outDetailUv = inUv * fx.offsets.w;
    vec3 p = world.xyz / world.w;
    vec4 l = effectLight(0, p);
    vec3 h = normalize(normalize(view.eye.xyz - p) + l.xyz);
    vec3 n = worldNormal(inNormal);
    if (fx.counts.z == 0) {
        outNormal = clamp(n * 0.5 + 0.5, 0.0, 1.0);
        outLight = clamp(l * 0.5 + 0.5, 0.0, 1.0);
        outHalf = h * 0.5 + 0.5;
    } else {
        outNormal = n;
        outLight = l;
        outHalf = h;
    }
}
