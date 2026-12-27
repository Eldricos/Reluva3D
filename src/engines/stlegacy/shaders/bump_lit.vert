// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bump techniques lit per pixel (render/effects.h's kBumpLit), a pass
// a light: the ways to the light and to the half vector in the surface's
// tangent space, not made unit length again; where the technique hands
// them on as colours, clamped to 0 to 1 as Direct3D 9's vs_1_1 colour
// outputs are, which loses their negative parts. Also the detail map's
// coordinates, the point in the shadow map and in the world, and
// planet_lava's glow.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 5) in vec3 inTangent;
layout(location = 6) in vec3 inBinormal;

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outLight; // xyz: towards it; w: how much reaches
layout(location = 2) out vec3 outHalf;
layout(location = 3) out vec2 outDetailUv;
layout(location = 4) out vec4 outShadow;
layout(location = 5) out vec3 outWorld;
layout(location = 6) out vec3 outLava;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = cloaked(view.viewProj * world);
    outUv = inUv;
    outDetailUv = inUv * fx.offsets.w;
    outShadow = shadowCoord(world);
    vec3 p = world.xyz / world.w;
    outWorld = p;
    vec4 l = effectLight(0, p);
    vec3 h = normalize(normalize(view.eye.xyz - p) + l.xyz);
    outLight = vec4(toTangent(l.xyz, inTangent, inBinormal), l.w);
    outHalf = toTangent(h, inTangent, inBinormal);
    if ((fx.counts.y & 32) != 0) {
        outLight = clamp(outLight, 0.0, 1.0);
        outHalf = clamp(outHalf, 0.0, 1.0);
    }
    outLava = vec3(0.0);
    if ((fx.counts.y & 64) != 0) {
        // Each place pulses at a speed and phase of its own, by the sum
        // of its coordinates in the model; HLSL's fmod keeps the sign.
        float sum = inPos.x + inPos.y + inPos.z;
        float phase = sum - 6.28 * trunc(sum / 6.28);
        float speed = (sum - trunc(sum)) * 1.5 + 0.5;
        outLava = vec3(clamp(-0.1 + 1.2 * ((sin(view.eye.w * speed + phase) + 1.0) / 2.0), 0.0, 1.0));
    }
}
