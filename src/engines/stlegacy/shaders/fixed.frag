// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The fixed function's first stage, the texture times the lit colour
// (colour and alpha: Modulate), then the specular colour added.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inDiffuse;
layout(location = 2) in vec3 inSpecular;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;

void main() {
    vec4 c = texture(diffuseMap, inUv) * inDiffuse;
    outColor = vec4(c.rgb + inSpecular, c.a);
}
