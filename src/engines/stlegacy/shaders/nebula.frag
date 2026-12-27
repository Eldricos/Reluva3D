// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A nebula's sheet: nothing where the texture is black, else the vertex
// colour times the texture, coloured by the cloud volume where the model
// lies in it (its red weighing the material's diffuse, one less its green
// the ambient) and faded by the cloud's green; drawn only where alpha is
// above 0.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 4) in vec3 inVolume;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler3D cloudMap;

// render/effects.h's NebulaFragmentUniforms.
layout(set = 3, binding = 0) uniform Nebula {
    vec4 diffuse; // the material's
    vec4 ambient;
} neb;

void main() {
    vec4 c1 = texture(diffuseMap, inUv);
    // The texture's red at most one 255th: transparent, which the alpha
    // test takes away.
    if (c1.r <= 1.0 / 255.0)
        discard;
    vec3 cloud = texture(cloudMap, inVolume).rgb;
    vec4 tint = cloud.r * neb.diffuse + (1.0 - cloud.g) * neb.ambient;
    vec4 o = vec4(inColor.rgb * c1.rgb * tint.rgb, inColor.a * c1.a * cloud.g);
    if (!(o.a * 255.0 >= 0.5))
        discard;
    outColor = o;
}
