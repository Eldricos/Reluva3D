// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Hull damage's decal (Decal's BaseOnly): lit per vertex by the first two
// lights over the material's ambient, unclamped, and a pulse for its fire
// that moves with time, at a phase of its own at each vertex.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outDiffuse;
layout(location = 2) out float outPulse;

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = view.viewProj * world;
    outUv = inUv;
    vec3 p = world.xyz / world.w;
    vec3 n = worldNormal(inNormal);
    vec3 lit = fx.ambient.rgb;
    for (int i = 0; i < 2; ++i) {
        vec4 l = effectLight(i, p);
        lit += fx.lightColor[i].rgb * l.w * max(dot(n, l.xyz), 0.0) * fx.diffuse.rgb;
    }
    outDiffuse = vec4(lit, fx.diffuse.a);
    // 0.4 (1 + sin(1.7 t + pi's the sum of the way to the vertex and of its
    // texture coordinates)), pi as 3.14.
    vec3 seed = (length(inPos) > 0.0 ? normalize(inPos) : vec3(0.0)) * 3.14;
    vec2 uv = inUv * 3.14;
    outPulse = 0.4 * (1.0 + sin(view.eye.w * 1.7 + seed.x + seed.y + seed.z + uv.x + uv.y));
}
