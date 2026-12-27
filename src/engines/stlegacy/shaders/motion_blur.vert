// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// ScreenZoomMotionBlur's quad: its corners pushed into the screen by the
// projection the game gives (Direct3D's, looking along +z), further at the
// edges as the zoom's half second goes by, with a streak away from the
// middle growing with it.
#version 450
#extension GL_GOOGLE_include_directive : require

#include "effect.glsl"

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec2 outVelocity;

void main() {
    float t = min(view.eye.w * 2.0, 1.0);
    // The effect's aspect ratio is its own 4:3, not the screen's.
    float pushed = 5.0 - max(abs(inPos.x), abs(inPos.y * 1.333)) * t * 5.0;
    vec4 p = fx.matrix * vec4(inPos.xy, pushed, 1.0);
    vec2 v = length(p.xy) > 0.0 ? normalize(p.xy) * 0.025 * t : vec2(0.0);
    outVelocity = vec2(-v.x, v.y);
    gl_Position = vec4(p.xy, 0.5, p.w);
    outUv = inUv + fx.offsets.xy;
}
