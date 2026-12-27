// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The decal's colour: the diffuse texture lit and darkened as its opacity
// falls, opaque, with the two fires (the specular and detail slots, the
// second at half the tiling) pulsing and the sparks (the normal slot)
// added by the opacity.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inDiffuse;
layout(location = 2) in float inPulse;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D sparksMap; // the normal slot
layout(set = 2, binding = 2) uniform sampler2D fireMap;   // the specular slot
layout(set = 2, binding = 3) uniform sampler2D fire2Map;  // the detail slot

// render/effects.h's DecalFragmentUniforms.
layout(set = 3, binding = 0) uniform Decal {
    vec4 params; // x: the tiling; y: the opacity
} decal;

void main() {
    vec2 uv = inUv * decal.params.x;
    float opacity = decal.params.y;
    vec3 c = clamp((texture(diffuseMap, uv) * inDiffuse).rgb - (1.0 - opacity), 0.0, 1.0);
    c += texture(fireMap, uv).rgb * inPulse * opacity;
    c += texture(fire2Map, inUv * decal.params.x * 0.5).rgb * inPulse * 2.0 * 2.0 * opacity;
    c += texture(sparksMap, uv).rgb * opacity;
    outColor = vec4(c, 1.0);
}
