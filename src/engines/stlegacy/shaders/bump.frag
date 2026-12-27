// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The bump program's colour: the diffuse texture lit by the ambient light
// and the directed light by the normal map's normal, plus the specular
// map times a highlight.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec3 inLight;
layout(location = 2) in vec3 inHalf;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D normalMap; // rgb: the normal along tangent, binormal, normal, 0 to 1 as -1 to 1
layout(set = 2, binding = 2) uniform sampler2D specularMap;

layout(set = 3, binding = 0) uniform Material {
    vec4 ambient;  // rgb
    vec4 diffuse;  // rgb: the directed light's colour
    vec4 specular; // rgb: the highlight's colour; w: its power
} material;

void main() {
    vec4 base = texture(diffuseMap, inUv);
    vec3 n = normalize(texture(normalMap, inUv).rgb * 2.0 - 1.0);
    vec3 l = normalize(inLight);
    vec3 h = normalize(inHalf);
    float lit = max(dot(n, l), 0.0);
    // No highlight on a side facing away from the light.
    float highlight = lit > 0.0 ? pow(max(dot(n, h), 0.0), material.specular.w) : 0.0;
    vec3 c = base.rgb * (material.ambient.rgb + material.diffuse.rgb * lit) +
             texture(specularMap, inUv).rgb * material.specular.rgb * highlight;
    outColor = vec4(c, base.a);
}
