// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Bloom's and glow's blurs: taps of the source along a line, each a weight
// of it, the sum scaled.
#version 450

layout(location = 0) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D source;

// render/effects.h's BlurFragmentUniforms.
layout(set = 3, binding = 0) uniform Blur {
    vec4 taps[13]; // xy: the offset, in texture coordinates; z: the weight
    vec4 params;   // x: the scale
    ivec4 counts;  // x: the taps; y: each tap's coordinates clamped to 0 to 1
} blur;

void main() {
    vec4 sum = vec4(0.0);
    for (int i = 0; i < 13 && i < blur.counts.x; ++i) {
        vec2 uv = inUv + blur.taps[i].xy;
        if (blur.counts.y != 0)
            uv = clamp(uv, 0.0, 1.0);
        sum += texture(source, uv) * blur.taps[i].z;
    }
    outColor = sum * blur.params.x;
}
