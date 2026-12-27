// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// BinkConversion at Medium and above: a movie's three planes, each read
// from its red, turned to a colour by the rows the game gives.
#version 450

layout(location = 0) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D luminance;
layout(set = 2, binding = 1) uniform sampler2D chrominanceR;
layout(set = 2, binding = 2) uniform sampler2D chrominanceB;

// render/effects.h's BinkFragmentUniforms: Mad3D_BinkToR, ToG, ToB and Constants.
layout(set = 3, binding = 0) uniform Bink {
    vec4 rows[4];
} bk;

void main() {
    vec4 c = vec4(texture(luminance, inUv).r, texture(chrominanceR, inUv).r, texture(chrominanceB, inUv).r, bk.rows[3].x);
    outColor = vec4(dot(bk.rows[0], c), dot(bk.rows[1], c), dot(bk.rows[2], c), bk.rows[3].w);
}
