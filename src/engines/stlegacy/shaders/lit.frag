// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The vertex-lit techniques' colour: the texture times the lit colour and
// an ambient of the pass's own (clamped where the technique clamps it),
// plus the highlight; alpha the material's, times the texture's where the
// technique takes it. The second map is the technique's: a specular map
// times the highlight (white where there's none), a detail map scaling
// the texture, or the shadow map darkening the light and the highlight.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "shadow.glsl"

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inDiffuse;
layout(location = 2) in vec3 inSpecular;
layout(location = 3) in vec2 inDetailUv;
layout(location = 4) in vec4 inShadow;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;
layout(set = 2, binding = 1) uniform sampler2D secondMap;

// render/effects.h's LitFragmentUniforms.
layout(set = 3, binding = 0) uniform Lit {
    vec4 ambient; // rgb: added to the lit colour
    ivec4 flags;  // x: clamp the lit colour and ambient; y: the texture's alpha taken; z: the second map's kind
    vec4 shadow;  // x: the shadow map's texel size; y: its size
    vec4 detailScalar;
    vec4 detailOffset;
} lit;

void main() {
    vec4 base = texture(diffuseMap, inUv);
    vec3 diffuse = inDiffuse.rgb;
    vec3 highlight = inSpecular;
    if (lit.flags.z == 0) {
        highlight *= texture(secondMap, inUv).rgb;
    } else if (lit.flags.z == 1) {
        base *= texture(secondMap, inDetailUv) * lit.detailScalar + lit.detailOffset;
    } else {
        float s = shadowed(secondMap, inShadow, lit.shadow);
        diffuse *= s;
        highlight *= s;
    }
    vec3 light = diffuse + lit.ambient.rgb;
    if (lit.flags.x != 0)
        light = clamp(light, 0.0, 1.0);
    outColor = vec4(base.rgb * light + highlight, lit.flags.y != 0 ? base.a * inDiffuse.a : inDiffuse.a);
}
