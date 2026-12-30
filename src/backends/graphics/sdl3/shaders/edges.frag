// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Edge smoothing, its first pass: where the frame's brightness jumps,
// against the pixel to the left (r) and the one above (g). A jump is an
// edge past a threshold, unless a jump beside it is more than twice as
// large, which marks the real edge there (the local contrast of Jimenez
// et al.'s SMAA paper). Resource sets follow SDL_gpu.h: a fragment
// shader's textures are set 2.
#version 450

layout(location = 0) out vec4 outEdges;

layout(set = 2, binding = 0) uniform sampler2D frame;

const float kThreshold = 0.1; // of the brightness's range: below, no edge

float luma(ivec2 p) {
    ivec2 last = textureSize(frame, 0) - 1;
    vec3 c = texelFetch(frame, clamp(p, ivec2(0), last), 0).rgb;
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    float here = luma(p);
    float left = abs(here - luma(p + ivec2(-1, 0)));
    float top = abs(here - luma(p + ivec2(0, -1)));
    // At the frame's left and top, no edge with what isn't there.
    if (p.x == 0)
        left = 0.0;
    if (p.y == 0)
        top = 0.0;
    // The largest jump around both: the other three of this pixel's, and
    // the same way one pixel further on.
    float right = abs(here - luma(p + ivec2(1, 0)));
    float bottom = abs(here - luma(p + ivec2(0, 1)));
    float leftLeft = abs(luma(p + ivec2(-1, 0)) - luma(p + ivec2(-2, 0)));
    float topTop = abs(luma(p + ivec2(0, -1)) - luma(p + ivec2(0, -2)));
    float most = max(max(max(left, top), max(right, bottom)), max(leftLeft, topTop));
    bool isLeft = left > kThreshold && left * 2.0 >= most;
    bool isTop = top > kThreshold && top * 2.0 >= most;
    outEdges = vec4(isLeft ? 1.0 : 0.0, isTop ? 1.0 : 0.0, 0.0, 1.0);
}
