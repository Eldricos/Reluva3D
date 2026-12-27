// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// ScreenZoomMotionBlur's colour: eight reads of the screen's copy along
// the streak, averaged (the copy mirrored past its edges); opaque.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec2 inVelocity;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D screenCopy;

void main() {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 8; ++i) {
        vec2 uv = inVelocity * float(i) / 8.0 + inUv;
        sum += texture(screenCopy, 1.0 - abs(mod(uv, 2.0) - 1.0)).rgb;
    }
    outColor = vec4(sum / 8.0, 1.0);
}
