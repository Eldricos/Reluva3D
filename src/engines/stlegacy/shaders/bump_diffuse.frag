// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bump techniques' colour: the ambient plus the light by how much the
// normal map's normal faces it (the interpolated way to it not made unit
// length again), clamped, times the diffuse texture; alpha the texture's
// times the material's.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inLight;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D normalMap; // rgb: the normal, 0 to 1 as -1 to 1

// render/effects.h's BumpDiffuseFragmentUniforms.
layout(set = 3, binding = 0) uniform BumpDiffuse {
    vec4 ambient; // rgb: the base pass's, none in the passes after
    vec4 diffuse; // the material's
    vec4 light;   // rgb: the pass's light's colour
} bump;

void main() {
    vec4 base = texture(diffuseMap, inUv);
    vec3 n = texture(normalMap, inUv).rgb * 2.0 - 1.0;
    float facing = max(dot(n, inLight.xyz), 0.0) * inLight.w;
    vec3 lit = clamp(bump.ambient.rgb + bump.diffuse.rgb * bump.light.rgb * facing, 0.0, 1.0);
    outColor = vec4(lit * base.rgb, base.a * bump.diffuse.a);
}
