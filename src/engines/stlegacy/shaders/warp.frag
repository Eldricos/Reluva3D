// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Warp's flash: the copy of the screen brightened with time, opaque.
#version 450

layout(location = 0) in vec2 inUv;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D screenCopy; // mirrored at its edges

// render/effects.h's WarpFragmentUniforms.
layout(set = 3, binding = 0) uniform Warp {
    vec4 time; // x: the effects' time
} warp;

void main() {
    vec3 c = texture(screenCopy, inUv).rgb;
    outColor = vec4(c + c * warp.time.x * 1.7, 1.0);
}
