// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Bloom's bright pass: the scene scaled so that the threshold becomes a
// middle grey of 0.18, the bright parts raised further against a white of
// 0.8, then what's left above 5 squeezed into 0 to 1.
#version 450

layout(location = 0) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D source;

// render/effects.h's BrightFragmentUniforms.
layout(set = 3, binding = 0) uniform Bright {
    vec4 threshold; // x
} bright;

void main() {
    vec3 c = texture(source, inUv).rgb * (0.18 / (bright.threshold.x + 0.001));
    c *= 1.0 + c / (0.8 * 0.8);
    c = max(c - 5.0, 0.0);
    outColor = vec4(c / (10.0 + c), 1.0);
}
