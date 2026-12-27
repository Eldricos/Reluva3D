// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The texture times a colour, for the effects that only colour what they
// draw (render/effects.h lists them): the colour the call's, times the
// vertex colour where the technique takes it, scaled; alpha the
// texture's times the colour's, or the colour's alone; then the alpha
// test the pass asks for, and SelfIllumination's clipping plane at Medium
// and above.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec3 inWorld;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D diffuseMap;

// render/effects.h's ModulateFragmentUniforms.
layout(set = 3, binding = 0) uniform Modulate {
    vec4 color;
    vec4 params;  // x: scale; y: the alpha test's reference, 0 to 1
    ivec4 flags;  // x: the vertex colour taken; y: the texture's alpha taken; z: the alpha test, as gfx::Compare; w: clipped
    vec4 clipPoint;
    vec4 clipNormal; // nothing clipped where it's zero
} tint;

bool passes(float a) {
    // Direct3D compares the alpha as a whole number of 255ths.
    float v = floor(clamp(a, 0.0, 1.0) * 255.0 + 0.5);
    float ref = floor(tint.params.y * 255.0 + 0.5);
    switch (tint.flags.z) {
    case 0: return false;
    case 1: return v < ref;
    case 2: return v == ref;
    case 3: return v <= ref;
    case 4: return v > ref;
    case 5: return v != ref;
    case 6: return v >= ref;
    default: return true;
    }
}

void main() {
    if (tint.flags.w != 0 && dot(inWorld - tint.clipPoint.xyz, tint.clipNormal.xyz) < 0.0)
        discard;
    vec4 t = texture(diffuseMap, inUv);
    vec4 c = tint.color * (tint.flags.x != 0 ? inColor : vec4(1.0));
    vec4 o = vec4(t.rgb * c.rgb * tint.params.x, tint.flags.y != 0 ? t.a * c.a * tint.params.x : c.a);
    if (!passes(o.a))
        discard;
    outColor = o;
}
