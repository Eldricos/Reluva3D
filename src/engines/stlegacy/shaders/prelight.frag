// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// NebulaPrelight at Medium and above: the texture times the material's
// colour, faded by the cloud volume's green where the model lies in it.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 4) in vec3 inVolume;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler3D cloudMap;

// render/effects.h's PrelightFragmentUniforms.
layout(set = 3, binding = 0) uniform Prelight {
    vec4 color; // the material's diffuse
} pre;

void main() {
    outColor = texture(diffuseMap, inUv) * pre.color * texture(cloudMap, inVolume).g;
}
