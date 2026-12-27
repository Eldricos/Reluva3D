// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Direct3D 9's fixed-function lighting, as its documentation gives the
// equations, for the effects' FixedDiffuse technique: up to four point
// lights, each with its range and its attenuation, on a material lit
// with the camera's place (LocalViewer), the normals made unit length.
// The technique sets each light's range to where the game's light ends
// and its attenuation to match it there (render/effects.h says how).
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outDiffuse;  // emissive, ambient and diffuse, clamped; a: the material's
layout(location = 2) out vec3 outSpecular; // clamped

void main() {
    vec4 world = view.model * vec4(inPos, 1.0);
    gl_Position = view.viewProj * world;
    outUv = inUv;
    vec3 p = world.xyz / world.w;
    vec3 n = worldNormal(inNormal);
    vec3 toEye = normalize(view.eye.xyz - p);
    // The technique's emissive is the material's ambient; the lights'
    // own ambient is none.
    vec3 lit = fx.ambient.rgb + fx.ambient.rgb * fx.globalAmbient.rgb;
    vec3 highlight = vec3(0.0);
    for (int i = 0; i < 4 && i < fx.counts.x; ++i) {
        float range = fx.lightPosition[i].w + fx.lightColor[i].w;
        vec3 d = fx.lightPosition[i].xyz - p;
        float dist = length(d);
        if (range <= 0.0 || dist > range)
            continue;
        vec3 l = dist > 0.0 ? d / dist : vec3(0.0);
        // 1 / (a0 + a1 d + a2 d^2) with a0 the reach over the range, each
        // next one the last over the range again.
        float a0 = fx.lightColor[i].w / range;
        float a1 = a0 / range;
        float a2 = a1 / range;
        float sum = a0 + a1 * dist + a2 * dist * dist;
        float atten = sum > 0.0 ? 1.0 / sum : 1.0;
        lit += fx.diffuse.rgb * fx.lightColor[i].rgb * max(dot(n, l), 0.0) * atten;
        if ((fx.counts.y & 8) != 0) {
            vec3 h = normalize(toEye + l);
            highlight += fx.specular.rgb * fx.lightColor[i].rgb * pow(max(dot(n, h), 0.0), fx.specular.w) * atten;
        }
    }
    outDiffuse = vec4(clamp(lit, 0.0, 1.0), fx.diffuse.a);
    outSpecular = clamp(highlight, 0.0, 1.0);
}
