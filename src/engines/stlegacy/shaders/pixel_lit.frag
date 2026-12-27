// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The colour of the techniques lighting the vertex's normal per pixel:
// the light by how much the normal faces it, the highlight by the half
// vector's power times the specular map, none on a side facing away, both
// times the light's reach; the ambient added and clamped, times the
// diffuse texture (scaled by the detail map in DiffuseSpecularDetail's
// technique), plus the highlight.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inLight;
layout(location = 3) in vec3 inHalf;
layout(location = 4) in vec2 inDetailUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D specularMap;
layout(set = 2, binding = 2) uniform sampler2D detailMap;

// render/effects.h's PixelLitFragmentUniforms.
layout(set = 3, binding = 0) uniform PixelLit {
    vec4 ambient;
    vec4 diffuse;
    vec4 specular; // w: the power
    vec4 light;    // rgb: the pass's light's colour
    vec4 detailScalar;
    vec4 detailOffset;
    ivec4 flags; // x: 0 SpecularFull's, packed; 1 DiffuseSpecularDetail's
} pl;

void main() {
    vec4 base = texture(diffuseMap, inUv);
    vec3 spec = texture(specularMap, inUv).rgb;
    float facing;
    float glint;
    vec4 diffMat = base;
    float alpha = pl.diffuse.a;
    if (pl.flags.x == 0) {
        vec3 n = normalize(inNormal * 2.0 - 1.0);
        facing = clamp(dot(n, inLight.xyz * 2.0 - 1.0), 0.0, 1.0);
        glint = clamp(dot(n, inHalf * 2.0 - 1.0), 0.0, 1.0);
    } else {
        vec3 n = normalize(inNormal);
        facing = clamp(dot(n, normalize(inLight.xyz)), 0.0, 1.0);
        glint = clamp(dot(n, normalize(inHalf)), 0.0, 1.0);
        diffMat = base * (texture(detailMap, inDetailUv) * pl.detailScalar + pl.detailOffset);
        alpha *= diffMat.a;
    }
    if (facing <= 0.0)
        glint = 0.0;
    vec3 h = spec * pl.light.rgb * pow(glint, pl.specular.w) * inLight.w;
    vec3 d = pl.diffuse.rgb * pl.light.rgb * facing * inLight.w;
    outColor = vec4(clamp(d + pl.ambient.rgb, 0.0, 1.0) * diffMat.rgb + h, alpha);
}
