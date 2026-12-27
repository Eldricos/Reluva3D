// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The vertex-lit techniques' colour: the texture times the lit colour and
// an ambient of the pass's own (clamped where the technique clamps it),
// plus the highlight, times the specular map where there is one (white
// where there isn't); alpha the material's, times the texture's where the
// technique takes it.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inDiffuse;
layout(location = 2) in vec3 inSpecular;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D specularMap;

// render/effects.h's LitFragmentUniforms.
layout(set = 3, binding = 0) uniform Lit {
    vec4 ambient; // rgb: added to the lit colour
    ivec4 flags;  // x: clamp the lit colour and ambient; y: the texture's alpha taken
} lit;

void main() {
    vec4 base = texture(diffuseMap, inUv);
    vec3 light = inDiffuse.rgb + lit.ambient.rgb;
    if (lit.flags.x != 0)
        light = clamp(light, 0.0, 1.0);
    vec3 c = base.rgb * light + inSpecular * texture(specularMap, inUv).rgb;
    outColor = vec4(c, lit.flags.y != 0 ? base.a * inDiffuse.a : inDiffuse.a);
}
