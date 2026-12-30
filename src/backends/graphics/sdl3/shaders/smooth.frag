// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Edge smoothing, its last pass: each pixel mixed with the four around
// it by the shares the second pass found (weights.frag), its own edges'
// at this pixel and its right and lower neighbours' at theirs; then
// through the brightness curve, as the brightness pass would. A pixel
// `smoothable` keeps (edges.frag) is left as it is.
#version 450

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D frame;
layout(set = 2, binding = 1) uniform sampler2D weights;
layout(set = 2, binding = 2) uniform sampler2D smoothable;

layout(set = 3, binding = 0) uniform Smooth {
    vec4 params; // x: 1 / gamma
};

vec4 at(sampler2D t, ivec2 p) {
    return texelFetch(t, clamp(p, ivec2(0), textureSize(t, 0) - 1), 0);
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec2 size = textureSize(frame, 0);
    vec4 own = at(weights, p);
    float fromAbove = own.g;
    float fromLeft = own.a;
    float fromBelow = p.y + 1 < size.y ? at(weights, p + ivec2(0, 1)).r : 0.0;
    float fromRight = p.x + 1 < size.x ? at(weights, p + ivec2(1, 0)).b : 0.0;
    float total = fromAbove + fromLeft + fromBelow + fromRight;
    vec3 c = at(frame, p).rgb;
    ivec2 maskSize = textureSize(smoothable, 0);
    bool kept = texelFetch(smoothable, min(p * maskSize / size, maskSize - 1), 0).r < 0.5;
    if (total > 0.0 && !kept) {
        float keep = 1.0 - min(total, 1.0);
        float scale = total > 1.0 ? 1.0 / total : 1.0;
        c = c * keep + scale * (fromAbove * at(frame, p + ivec2(0, -1)).rgb +
                                fromBelow * at(frame, p + ivec2(0, 1)).rgb +
                                fromLeft * at(frame, p + ivec2(-1, 0)).rgb +
                                fromRight * at(frame, p + ivec2(1, 0)).rgb);
    }
    outColor = vec4(params.x == 1.0 ? c : pow(c, vec3(params.x)), 1.0);
}
